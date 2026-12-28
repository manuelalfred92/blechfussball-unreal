#pragma once
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

// P8: Debug-Ansicht bf.ShowHitbox (0/1, Standard 0).
// Setzbar per Exec (Konsole) und per Kommandozeile -bf.ShowHitbox=1;
// die Kommandozeilen-Auswertung erfolgt zusaetzlich explizit in
// ABFPlayerController::BeginPlay (BFParseShowHitboxFromCommandLine),
// damit der Schalter unabhaengig vom CVar-Initialisierungszeitpunkt wirkt.
// Sichtbarmachung erfolgt ueber echte Komponenten (Debug-Kantenbox,
// Rad-Zylinder, Ballringe, Backend-Text) in den Aktoren - DrawDebug*
// landet im -game-Lauf nicht im FScreenshotRequest-Bild (25.12. pixelgeprueft:
// 0 gelbe/cyan/gruene Pixel), daher keine DrawDebug*-Funktionen mehr.
extern TAutoConsoleVariable<int32> CVar_BFShowHitbox;

bool BFShowHitboxEnabled();
void BFParseShowHitboxFromCommandLine();

// D1: Dev-Modus aus dem Pausenmenue (nur Optik, nicht gespeichert, Start AUS).
// Solange aktiv, zeigt bf.ShowHitbox die Hitboxen unabhaengig vom CVar.
extern bool G_BFDevMode;
bool GetBFDevMode();
void SetBFDevMode(bool bEnabled);
void ToggleBFDevMode();

// P11-2: Dreh-/Angelpunkt des Sicht-Autos, -bf.CarPivot=0|1 (Standard 1,
// reine Optik). 0 = Actor-Ursprung Sichtmitte in Welt-Hochachse
// (P9-Feedback 11), 1 = Actor-Ursprung = angezeigte SimPos mit lokalem
// CarVisualOffset. Nur Anzeige: Pi/Collision/Protokoll unberuehrt.
extern int32 G_BFCarPivot;
int32 GetBFCarPivot();
void SetBFCarPivot(int32 Value);
// Token-genau wie BFParseSteerScaleFromCommandLine (Punkt in -bf.CarPivot=
// wird von der Engine zerlegt); Fehlt/ungueltig -> 1 (Standard).
int32 BFParseCarPivotFromCommandLine(const FString& CommandLine);
// Aus FCommandLine::Get() setzen und einmal loggen (bf.CarPivot=...).
void BFApplyCarPivotFromCommandLine();

// P11-3/P12e: Hitbox-Form des RocketSim-Autos, -bf.HitboxMode=0|1|2
// (P12e: Standard = Profil-Standard, rl_nah 2 / custom 1). 0 = Octane
// (120,507 x 86,699 x 38,659), 1 = Sichtmodell-passend (209 x 116,6 x 57,1),
// 2 = formnahe konvexe Huelle aus dem Seitenprofil (BFGetShapeHullProfile,
// 10 Punkte, flaches Dach, Unterboden 18,4 ueber Boden; alle Autos gleich).
// Nur Physik (Host entscheidet); wird zentral in
// ABFGameMode::BeginPlay an BFRS uebergeben, bevor Autos angelegt werden.
// Legacy unveraendert. BFConfig::HitboxModeDefault bleibt 1.
extern int32 G_BFHitboxMode;
int32 GetBFHitboxMode();
void SetBFHitboxMode(int32 Value);
// Token-genau wie BFParseCarPivotFromCommandLine (Punkt in -bf.HitboxMode=
// wird von der Engine zerlegt); explizit 0 -> 0, 2 -> 2, sonst 1;
// Fehlt/ungueltig -> Profil-Standard (GetBFPhysicsProfileData().HitboxMode).
int32 BFParseHitboxModeFromCommandLine(const FString& CommandLine);
// Aus FCommandLine::Get() setzen und einmal loggen (bf.HitboxMode=...).
void BFApplyHitboxModeFromCommandLine();

// Entwicklungs-Limiter: ausserhalb von Shipping 60 FPS (t.MaxFPS).
// -bf.MaxFPS=<n> aendert den Wert, 0 = unbegrenzt. Die FPS-Messung
// (-autoshot) laeuft ohne diese Angabe unbegrenzt.
void BFApplyDevFrameLimit();
// Einfarbige Debug-Komponente aus dem Engine-BasicShapeMaterial faerben.
void BFPaintDebugMesh(class UStaticMeshComponent* C, const FLinearColor& Col);
