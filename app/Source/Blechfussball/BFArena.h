#pragma once
#include "CoreMinimal.h"

class UWorld;
class UMaterialInstanceDynamic;
struct FBFPadVisual
{
	class AActor* Actor = nullptr;      // Haupt-Pad (Scheibe)
	class AActor* RingActor = nullptr;  // Leucht-Ring darunter
	UMaterialInstanceDynamic* PadMat = nullptr;
	UMaterialInstanceDynamic* RingMat = nullptr;
	FLinearColor BaseColor = FLinearColor::White;
	FLinearColor RingColor = FLinearColor::White;
	float Phase = 0.f;
	bool Big = false;
};

namespace BFArena
{
	void Build(UWorld* World, TArray<FBFPadVisual>& OutPadVisuals);
	void SetPadVisible(const FBFPadVisual& Pad, bool Visible);
	// Sanftes Pulsieren der Pad-Materialien (nur Optik, keine Simulation).
	void PulsePads(const TArray<FBFPadVisual>& Pads, float TimeSeconds);
}
