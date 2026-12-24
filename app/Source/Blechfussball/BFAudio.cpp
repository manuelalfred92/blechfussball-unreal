#include "BFAudio.h"
#include "BFSettings.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

float BFAudio_DurationFor(EBFfXKind Kind)
{
	switch (Kind)
	{
	case EBFfXKind::Goal: return 0.9f;
	case EBFfXKind::Demolition: return 0.5f;
	case EBFfXKind::Go: return 0.35f;
	case EBFfXKind::Hit: return 0.15f;
	case EBFfXKind::Pickup: return 0.12f;
	case EBFfXKind::Beep: default: return 0.15f;
	}
}

UBFProcWave::UBFProcWave() : Super(FObjectInitializer())
{
	bOneShot = false;
	OneShotSeconds = 0.2f;
	FxKind = (int32)EBFfXKind::Beep;
	FxStrength = 1.0f;
	bMusicLoop = false;
	NumChannels = 1;
	SampleRate = 48000;
	SampleByteSize = 2;
	Duration = 0.f;
}

int32 UBFProcWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	const float Rate = 48000.f;
	if (OutAudio.Num() < NumSamples * 2) return 0;
	for (int32 i = 0; i < NumSamples; ++i)
	{
		float Sample = 0.f;
		// LCG noise (audio-thread only, no statics)
		NoiseState = NoiseState * 1103515245.f + 12345.f;
		const float Noise = (float)((int32)(NoiseState * 0.00001f) & 0x7FFF) / 16384.f - 1.f;
		if (bMusicLoop)
		{
			const float t = (float)MusicPos / Rate;
			float Freq = 440.f;
			const int32 Step = (int32)(t * 2.f) % 4;
			if (Step == 2) Freq = 554.37f;
			else if (Step == 3) Freq = 659.25f;
			Sample = sinf(2.f * M_PI * Freq * t);
			MusicPos++;
		}
		else if (bOneShot)
		{
			const float Total = OneShotSeconds * Rate;
			if (ShotPos < Total)
			{
				const float Progress = (float)ShotPos / Total;
				const float Envelope = 1.f - Progress;
				const float t = (float)ShotPos / Rate;
				switch (FxKind)
				{
				case (int32)EBFfXKind::Hit: Sample = Noise * FxStrength; break;
				case (int32)EBFfXKind::Goal: Sample = sinf(2.f * M_PI * (200.f + 500.f * Progress) * t) * FxStrength; break;
				case (int32)EBFfXKind::Demolition: Sample = Noise * FxStrength; break;
				case (int32)EBFfXKind::Pickup: Sample = sinf(2.f * M_PI * 880.f * t) * FxStrength; break;
				case (int32)EBFfXKind::Go: Sample = sinf(2.f * M_PI * 600.f * t) * FxStrength; break;
				case (int32)EBFfXKind::Beep: default: Sample = sinf(2.f * M_PI * 1000.f * t) * FxStrength; break;
				}
				Sample *= Envelope;
			}
			ShotPos++;
		}
		else
		{
			const float F = EngineFreq.load();
			Sample = (sinf(2.f * M_PI * F * LoopPhase) + 0.5f * sinf(2.f * M_PI * F * 2.f * LoopPhase)
				+ 0.25f * sinf(2.f * M_PI * F * 3.f * LoopPhase)) * EngineAmp.load()
				+ Noise * (WindAmp.load() + BoostAmp.load());
			LoopPhase += 1.f / Rate;
		}
		Sample = FMath::Clamp(Sample, -1.f, 1.f);
		const int16 Out = (int16)(Sample * 32767.f);
		OutAudio[i * 2] = (uint8)((Out >> 8) & 0xFF);
		OutAudio[i * 2 + 1] = (uint8)(Out & 0xFF);
	}
	return NumSamples;
}

void BFAudio_PlayFX(UWorld* World, EBFfXKind Kind, FVector Loc, float Strength)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer) return;
	if (G_BFSettings.bMuted) return;
	const float Volume = FMath::Clamp(G_BFSettings.MasterVolume * G_BFSettings.SfxVolume, 0.f, 1.f);
	if (Volume <= 0.f) return;

	UBFProcWave* Wave = NewObject<UBFProcWave>(World);
	Wave->bOneShot = true;
	Wave->OneShotSeconds = BFAudio_DurationFor(Kind);
	Wave->FxKind = (int32)Kind;
	Wave->FxStrength = FMath::Clamp(Strength, 0.f, 1.5f);
	Wave->Duration = Wave->OneShotSeconds;

	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), Loc, FRotator::ZeroRotator);
	if (!Actor) return;
	UAudioComponent* AC = NewObject<UAudioComponent>(Actor);
	AC->RegisterComponent();
	AC->SetWorldLocation(Loc);
	AC->SetSound(Wave);
	AC->SetVolumeMultiplier(Volume);
	AC->Play();
	const float Life = Wave->OneShotSeconds + 0.25f;
	FTimerHandle CleanupHandle;
	World->GetTimerManager().SetTimer(CleanupHandle, FTimerDelegate::CreateLambda([Actor]()
		{ if (IsValid(Actor)) Actor->Destroy(); }), Life, false);
}
