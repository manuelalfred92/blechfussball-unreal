#pragma once
#include "CoreMinimal.h"

class UWorld;
class UMaterialInstanceDynamic;
struct FBFPadVisual
{
	class AActor* Actor = nullptr;      // Haupt-Pad (leuchtende Scheibe)
	class AActor* RingActor = nullptr;  // Leucht-Ring
	class AActor* HousingActor = nullptr; // G1c: Metallgehaeuse darunter
	UMaterialInstanceDynamic* PadMat = nullptr;
	UMaterialInstanceDynamic* RingMat = nullptr;
	UMaterialInstanceDynamic* HousingMat = nullptr;
	FLinearColor BaseColor = FLinearColor::White;
	FLinearColor RingColor = FLinearColor::White;
	float Phase = 0.f;
	bool Big = false;
	// G3: Gluehsaeulen ueber dem Pad (nur Optik) + Material der Hauptsaeule
	TArray<class AActor*> GlowActors;
	UMaterialInstanceDynamic* GlowMat = nullptr;
	// G3: leuchtet der Pad gerade? (eingesammelt = sichtbar, aber dunkel)
	bool bGlowing = true;
};

namespace BFArena
{
	void Build(UWorld* World, TArray<FBFPadVisual>& OutPadVisuals);
	void SetPadVisible(FBFPadVisual& Pad, bool Visible);
	// Sanftes Pulsieren der Pad-Materialien (nur Optik, keine Simulation).
	void PulsePads(const TArray<FBFPadVisual>& Pads, float TimeSeconds);
}
