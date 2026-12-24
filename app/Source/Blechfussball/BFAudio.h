#pragma once
#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include <atomic>
#include "BFAudio.generated.h"

class UWorld;

/** Sound event types for procedural FX (played locally on every machine). */
UENUM()
enum class EBFfXKind : uint8
{
	Hit = 0,
	Goal,
	Demolition,
	Pickup,
	Beep,
	Go
};

/**
 * Procedural sound wave: synthesizes PCM live on the audio thread (mono, int16, 48 kHz).
 * No audio assets needed. One-shot mode (bOneShot=true) plays a fixed envelope;
 * loop mode synthesizes engine/music from atomic parameters written by the game thread.
 */
UCLASS()
class BLECHFUSSBALL_API UBFProcWave : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	UBFProcWave();

	//~ Begin USoundWaveProcedural
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
	//~ End USoundWaveProcedural

	bool bOneShot = false;
	float OneShotSeconds = 0.2f;
	int32 FxKind = 0; // EBFfXKind
	float FxStrength = 1.f;
	bool bMusicLoop = false;

	// Live parameters for engine loop (game thread writes, audio thread reads)
	std::atomic<float> EngineAmp{ 0.f };
	std::atomic<float> EngineFreq{ 90.f };
	std::atomic<float> BoostAmp{ 0.f };
	std::atomic<float> WindAmp{ 0.f };
	std::atomic<int64> MusicPos{ 0 };

	void ResetShot() { ShotPos = 0; NoiseState = 12345.f; }

private:
	int64 ShotPos = 0;      // audio-thread only
	float NoiseState = 12345.f; // LCG state, audio-thread only
	float LoopPhase = 0.f;  // audio-thread only
};

/** Play a one-shot procedural FX at a world position (local playback only). Respects G_BFSettings. */
BLECHFUSSBALL_API void BFAudio_PlayFX(UWorld* World, EBFfXKind Kind, FVector Loc, float Strength);
BLECHFUSSBALL_API float BFAudio_DurationFor(EBFfXKind Kind);
