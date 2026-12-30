#pragma once
#include "CoreMinimal.h"
#include "BFKeyBindings.h"

struct BFSettingsData
{
	FString PlayerName = TEXT("Spieler");
	float MasterVolume = 0.8f;
	float SfxVolume = 0.8f;
	float MusicVolume = 0.5f;
	bool bMuted = false;
	float CameraDistance = 270.f;
	float CameraHeight = 110.f;
	float CameraFov = 110.f;
	// Kamerawinkel in Grad: 0 = bisherige Sicht, positiv = Kamera blickt
	// steiler nach unten (mehr Auto/Boden), negativ = flacher (mehr Feld).
	float CameraAngle = 0.f;
	// P16 (Menue Einstellungen -> Kamera). Fehlende Zeilen = Standard, CameraRev
	// bleibt daher unveraendert.
	float CameraStiffness = 1.f;       // 0..1, 1 = kein Zusatzabstand bei Tempo
	float CameraSwivelSpeed = 5.f;     // 1..10, rechter Stick
	float CameraTransitionSpeed = 1.f; // 1..2, Wechsel Ball-/Autokamera
	bool bCameraShake = false;
	FString Profile = TEXT("rl_nah");
	int32 CameraRev = 0; // P12-2: Merker der Profil-Kamera-Defaults (Migration)
	bool bNightMode = false; // N2: Arena-Nachtmodus (Standard false = Tag)
	int32 CarModel = 0; // gewaehltes Sichtmodell (BFCarCatalog.h, 0 = Standard)
	int32 BallStyle = 0; // 0 = Blechball, 1 = Leder; online gilt die Wahl des Hosts
	// L2: Grafikmenue (siehe BFGraphics.h). Fehlende Zeilen = Standard.
	int32 ScreenRes = -1;   // -1 = automatisch (Bildschirmgroesse), 0 = 1080p, 1 = 1440p, 2 = 4K
	int32 FpsLimit = 120;   // 60, 100, 120 oder 240 (Obergrenze der Bildrate)
	int32 TsrStage = 0;     // 0 = Qualitaet (100 %), 1 = Ausgewogen (67 %), 2 = Leistung (50 %)
	int32 DetailLevel = 2;  // 0 = Niedrig (keine Rasenhalme), 1 = Mittel, 2 = Hoch (bisherige Optik)
	// L8: Raytracing in vier Stufen (BFGraphics.h): 0 = AUS, 1 = Niedrig, 2 = Mittel, 3 = Hoch.
	int32 RayTracing = 0;
	float Sensitivity = 1.0f;
	// Issue #3: Groesse der Namensschilder als Faktor (1,0 = bisher 34 uu,
	// Standard 1,5 = 51 uu, geklemmt 0,5..3,0).
	float NameTagScale = 1.5f;
	// Issue #2: Zerstörung (Demolition) beim Waehlen des Modus umschaltbar
	// (Standard AN wie bisher; gespeichert als Demolition=1/0).
	bool bDemolition = true;
	// Tastatur-Tastenbelegung (im Menue/Pausenmenue aenderbar; Standard = bisherige feste Belegung).
	FBFKeyBindingTable KeyBindings;
	void Load();
	void Save() const;
};
extern BFSettingsData G_BFSettings;

// Ballwahl: -bf.Ball=0|1 (nur fuer diesen Lauf) vor der gespeicherten Wahl.
int32 BFResolveBallStyle();

// Issue #3: Namensschild-Groesse; Standard 1,5, geklemmt auf 0,5..3,0
// (NaN -> Standard). Weltgroesse = 34 uu Basis mal Faktor.
inline constexpr float BFNameTagBaseWorldSize = 34.f;
inline float BFClampNameTagScale(float Scale)
{
	return FMath::IsNaN(Scale) ? 1.5f : FMath::Clamp(Scale, 0.5f, 3.0f);
}
inline float BFNameTagWorldSize(float Scale)
{
	return BFNameTagBaseWorldSize * BFClampNameTagScale(Scale);
}
// N2: -bf.Night=0|1 (token-genau): Rueckgabe -1 = kein Token, sonst 0/1.
int32 BFParseNightModeFromCommandLine(const FString& CommandLine);
// Vorrang: CLI-Token > Autoshot (ohne Token immer Tag) > gespeicherte Einstellung.
bool BFResolveNightModeValue(int32 CommandLineNight, bool bAutoShot, bool bSavedNight);
bool BFResolveNightMode();
// -bf.Car=N hat Vorrang vor der gespeicherten Auswahl (wird nicht gespeichert).
int32 BFResolveCarModel();
