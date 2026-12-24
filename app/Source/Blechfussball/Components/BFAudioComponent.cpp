#include "BFAudioComponent.h"
#include "../BFAudio.h"
#include "Engine/World.h"

UBFAudioComponent::UBFAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBFAudioComponent::PlayProceduralSound(EBFfXKind FxKind, float Strength, FVector Location)
{
	if (UWorld* World = GetWorld())
	{
		BFAudio_PlayFX(World, FxKind, Location, Strength);
	}
}
