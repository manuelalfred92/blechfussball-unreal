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

// N1: Lichtpresets Tag/Nacht. Tag = bisherige G2-Werte (unveraendert).
struct FBFLightPreset
{
	float SunIntensity = 3.2f;
	FLinearColor SunColor = FLinearColor(1.0f, 0.97f, 0.90f);
	float BounceIntensity = 1.5f;
	FLinearColor BounceColor = FLinearColor(0.78f, 0.95f, 1.0f);
	float FillIntensity = 1.10f;       // L10: leicht angehoben (Schattenwurf Dach/Tribuenen)
	FLinearColor FillColor = FLinearColor(0.82f, 0.93f, 1.0f);
	float SkyLightIntensity = 1.50f;   // L10: 1,25 -> 1,50 (Aufhellung der Schattenzonen)
	FLinearColor SkyLightColor = FLinearColor(1.0f, 1.0f, 1.0f);
	FLinearColor SkyLightLowerHemisphere = FLinearColor(0.20f, 0.26f, 0.16f);
	float SkyIntensity = 1.12f;
	FLinearColor SkyTint = FLinearColor(1.0f, 1.0f, 1.0f);
	float FloodIntensity = 12000.f;    // L10: Tag-Flutlicht 10.000 -> 12.000 (schattenlose Aufhellung)
	float FloodRadius = 6500.f;
	FLinearColor FloodColor = FLinearColor(0.93f, 0.96f, 1.0f);
	float FogDensity = 0.0025f;
	FLinearColor FogInscatter = FLinearColor(0.36f, 0.50f, 0.66f);
	FLinearColor FogDirectional = FLinearColor(1.0f, 0.94f, 0.84f);
	float LedIntensity = 3.0f;   // L2: Feld-LED-Streifen (Emissive)
	float PadBoost = 1.0f;       // L2: Boost-Pad-LEDs + Gluehsaeulen (Nacht heller)
	float GoalLedBoost = 1.0f;   // L2: LED-Band im Torrahmen (Nacht heller)
};

namespace BFArena
{
	const FBFLightPreset& GetLightPreset(bool bNight);
	// Wendet das Lichtpreset auf die Arena-Actors an (findet sie ueber Actor-Tags
	// BFNightSky/Sun/Bounce/Fill/SkyLight/Flood/Fog; ohne Actors passiert nichts).
	void ApplyLighting(UWorld* World, bool bNight);
	void Build(UWorld* World, TArray<FBFPadVisual>& OutPadVisuals);
	// P15b: massive Wandteile (Actor-Tag BFWallFade), die von aussen zwischen
	// Ballkamera und Auto/Ball stehen, werden durch dieses Glas ersetzt.
	class UMaterialInterface* MakeWallFadeMaterial(UWorld* World);
	void SetPadVisible(FBFPadVisual& Pad, bool Visible);
	// Sanftes Pulsieren der Pad-Materialien (nur Optik, keine Simulation).
	void PulsePads(const TArray<FBFPadVisual>& Pads, float TimeSeconds);
}
