#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BFAudioComponent.generated.h"

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnable))
class BLECHFUSSBALL_API UBFAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFAudioComponent();

	/**
	 * Plays a procedural sound effect.
	 * @param FxKind The type of sound effect to play.
	 * @param Strength The volume/intensity of the sound.
	 * @param Location The world location to play the sound at (if 3D).
	 */
	UFUNCTION(BlueprintCallable, Category = "Audio")
	void PlayProceduralSound(EBFfXKind FxKind, float Strength = 1.0f, FVector Location = FVector::ZeroVector);

private:
	// Playback is delegated to BFAudio_PlayFX (local procedural wave + transient actor).
};
