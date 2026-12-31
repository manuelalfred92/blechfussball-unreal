#pragma once
#include "CoreMinimal.h"

// P5a - Schmale Schnittstelle zu RocketSim (eigene Unreal-Modul BFRocketSim).
// Dieser Header bindet KEINE RocketSim-Header ein; die Implementierung
// (Private/BFRocketSim.cpp) ist die einzige Stelle mit RocketSim-Typen.
//
// KOORDINATEN: Alle Positionen, Geschwindigkeiten und Drehgeschwindigkeiten
// sind in RocketSim-Weltkoordinaten (UU, 1 UU = 1 cm) und in der RS-Achse
// der Rotation (FQuat aus der RS-Rotationsmatrix, Achsen RS.x/RS.y/RS.z).
// Die Umrechnung in BF-Koordinaten (BF.X = RS.Y, BF.Y = -RS.X, BF.Z = RS.Z)
// gehoert zum Adapter in P5b; die Z-Achse ist in beiden Systemen identisch,
// daher sind Ruhehoehen direkt vergleichbar.
// Teams: 0 = BLUE (RS y < 0), 1 = ORANGE (RS y > 0).
// Init darf nur einmal pro Prozess erfolgreich sein (RocketSim::Init ist
// einmalig); ein zweiter Aufruf mit gueltigem Ordner gibt true zurueck,
// ein Aufruf mit ungueltigem Ordner gibt false zurueck, bevor irgendetwas
// initialisiert wird (RocketSim kann sonst exit() aufrufen).
namespace BFRS
{
	struct FBFRSMappedCar
	{
		FVector Position = FVector::ZeroVector;       // RS-Koordinaten, UU
		FQuat Rotation = FQuat::Identity;             // RS-Achsen
		FVector Velocity = FVector::ZeroVector;       // RS-Koordinaten, UU/s
		FVector AngularVelocity = FVector::ZeroVector; // RS-Koordinaten, rad/s
		float Boost = 0.f;                            // 0..100
		bool IsOnGround = true;
		bool IsSupersonic = false;
		bool IsBoosting = false;
		bool HasJumped = false;   // CarState.hasJumped (aus RocketSim, fuer P7)
		bool HasFlipped = false;  // CarState.hasFlipped (aus RocketSim, fuer P7)
		bool IsDemoed = false;     // CarState.isDemoed (aus RocketSim, fuer P7)
		// CarState.ballHitInfo (RocketSim): nur bei BallHitValid vertrauenswuerdig.
		bool BallHitValid = false;
		uint64_t BallHitTick = 0;            // tickCountWhenHit (Arena-Tick des letzten Kontakts)
		FVector BallHitPos = FVector::ZeroVector;      // RS-Koordinaten: Ballposition beim Treffer
		FVector BallHitRelativePos = FVector::ZeroVector; // RS: Treffer relativ zur Ballposition
		FVector BallHitExtraVel = FVector::ZeroVector;    // RS: zusaetzliche Treffer-Geschwindigkeit
	};

	struct FBFRSBoostPad
	{
		FVector Position = FVector::ZeroVector; // RS-Koordinaten, UU
		bool Big = false;
		bool Active = true;
		float Cooldown = 0.f; // Sekunden
	};

	enum class EBFRSArenaEventType : uint8
	{
		Goal = 0,
		Bump = 1,
		Demolition = 2,
		PadPickup = 3
	};

	struct FBFRSArenaEvent
	{
		EBFRSArenaEventType Type = EBFRSArenaEventType::Goal;
		int32 CarIndex = -1;      // Bumper / Pad-Auto (Index in der Arena)
		int32 OtherCarIndex = -1; // Opfer (Bump/Demolition)
		int32 Team = -1;          // Tor: erzielendes Team; sonst Team von CarIndex
		int32 PadIndex = -1;      // PadPickup: Index in GetPads()
	};

	struct FBFRSBall
	{
		FVector Position = FVector::ZeroVector;       // RS-Koordinaten, UU
		FQuat Rotation = FQuat::Identity;             // RS-Achsen
		FVector Velocity = FVector::ZeroVector;       // RS-Koordinaten, UU/s
		FVector AngularVelocity = FVector::ZeroVector; // RS-Koordinaten, rad/s
	};

	// Prueft <CollisionMeshesRoot>\soccar\*.cmf, ohne RocketSim::Init zu
	// beruehren. Gibt false mit OutError zurueck, wenn der Ordner fehlt
	// oder keine .cmf-Datei enthaelt. Initialisierungsstatus unabhaengig.
	BFROCKETSIM_API bool ValidateMeshRoot(const FString& CollisionMeshesRoot, FString& OutError);

	// Initialisiert RocketSim mit absolutem Pfad. Validiert zuerst
	// (Ordner und cmf-Kopf); bei Fehler false mit OutError (kein
	// Absturz, kein exit()). Nach einem fehlgeschlagenen
	// RocketSim::Init-Versuch gibt jeder weitere Aufruf false mit
	// Meldung zurueck (kein zweiter Init-Versuch im selben Prozess).
	BFROCKETSIM_API bool Init(const FString& CollisionMeshesRoot, FString& OutError);

	BFROCKETSIM_API bool IsInitialized();

	// Ballmasse-Skalierung fuer neu erzeugte Arenen (P9-Testknopf):
	// ballMass = RLConst::BALL_MASS_BT * Scale. Standard 1.0 (RL-Wert).
	// Wird in CreateArena nach Arena::Create und vor dem Hinzufuegen
	// der Autos per MutatorConfig gesetzt; SetBallMassScale klemmt
	// auf 0.5..3.0 (NaN -> 1.0).
	BFROCKETSIM_API void SetBallMassScale(float Scale);
	BFROCKETSIM_API float GetBallMassScale();

	// Schwerkraft-Skalierung fuer neu erzeugte Arenen (P11-5-Testknopf):
	// gravity = Vec(0, 0, RLConst::GRAVITY_Z * Scale). Standard 1.0
	// (RL-Wert). Wird in CreateArena nach Arena::Create und vor dem
	// Hinzufuegen der Autos per MutatorConfig gesetzt (gemeinsam mit
	// Ballmasse in einem SetMutatorConfig-Aufruf); SetGravityScale
	// klemmt auf 0.8..1.5 (NaN -> 1.0).
	BFROCKETSIM_API void SetGravityScale(float Scale);
	BFROCKETSIM_API float GetGravityScale();

	// Balltreffer-Skalierung fuer neu erzeugte Arenen (P11-7-Testknopf):
	// MutatorConfig.ballHitExtraForceScale = Scale. Standard 1.0
	// (RL-Wert). Wird in CreateArena in EINEM SetMutatorConfig-Aufruf
	// gesetzt (gemeinsam mit Ballmasse/Schwerkraft/goalBaseThresholdY);
	// SetBallHitScale klemmt auf 0.3..1.5 (NaN -> 1.0).
	BFROCKETSIM_API void SetBallHitScale(float Scale);
	BFROCKETSIM_API float GetBallHitScale();

	// Hitbox-Form fuer neu hinzugefuegte Autos (P11-3/P12e):
	// 0 = Octane (120,507 x 86,699 x 38,659, Versatz 13,876/0/20,755),
	// 1 = passend zum x1,10-Sichtmodell (209 x 116,6 x 57,1, Versatz
	// 13,876/0/43,95; Raeder unveraendert),
	// 2 = formnahe konvexe Huelle aus dem Seitenprofil (5 Profilpunkte,
	// 10 3D-Punkte; flaches waagerechtes Dach auf Z 35,1, gerade Front-
	// schraege, Unterboden Z 1,4 = 18,4 ueber Boden wie Octane-Unterkante;
	// waehlbar per -bf.HitboxMode=2; alle Autos gleich; Raeder unveraendert,
	// Traegheit bleibt Octane). Gilt ab dem naechsten
	// AddOctaneCar-Aufruf; SetHitboxMode klemmt alles ausser 0/2 auf 1.
	// rl_nah-Standard ist seit P12m wieder 0 (Octane-Box wie RL).
	// Nur RocketSim - Legacy unberuehrt.
	BFROCKETSIM_API void SetHitboxMode(int32 Mode);
	BFROCKETSIM_API int32 GetHitboxMode();

	// Flache Diagnose-Sicht auf die effektive MutatorConfig der Arena
	// (P10b): wird aus Arena::GetMutatorConfig() gelesen, ohne eigene
	// Sollkonstanten zu pflegen. Gibt false zurueck, wenn der Handle
	// unbekannt ist. Kein SetMutatorConfig - rein lesend.
	struct FBFRSMutatorConfig
	{
		FVector Gravity = FVector::ZeroVector;
		float BallMass = 0.f;
		float BallRadius = 0.f;
		float BallDrag = 0.f;
		float BallMaxSpeed = 0.f;
		float BallWorldFriction = 0.f;
		float BallWorldRestitution = 0.f;
		float GoalBaseThresholdY = 0.f;
		float BallHitExtraForceScale = 1.f;
		float CarMass = 0.f;
		float CarWorldFriction = 0.f;
		float CarWorldRestitution = 0.f;
		float JumpAccel = 0.f;
		float JumpImmediateForce = 0.f;
		float BoostAccelGround = 0.f;
		float BoostAccelAir = 0.f;
		float BoostUsedPerSecond = 0.f;
		float CarSpawnBoostAmount = 0.f;
		bool bDemoEnabled = true; // MutatorConfig.demoMode != DISABLED (Issue #2)
	};
	BFROCKETSIM_API bool GetEffectiveMutatorConfig(int32 ArenaHandle, FBFRSMutatorConfig& Out);

	// Issue #2: Zerstörung (Demolition) einer bestehenden Arena umschalten.
	// true = RocketSim DemoMode::NORMAL, false = DemoMode::DISABLED (Kontakte
	// stossen nur noch an, kein Auto wird zerstoert). Setzt die MutatorConfig
	// neu; Ballmasse/-radius bleiben ungleich, daher kein Ball-Reset.
	// Gibt false zurueck, wenn der Handle unbekannt ist.
	BFROCKETSIM_API bool SetDemoEnabled(int32 ArenaHandle, bool bEnabled);

	// Erzeugt eine Soccar-Arena. Gibt einen Handle >= 0 zurueck oder -1.
	BFROCKETSIM_API int32 CreateArena(float TickRate = 120.f, FString* OutError = nullptr);

	// Fuegt ein Auto hinzu (Team 0/1, Slot fuer die Startposition). HitboxClass
	// waehlt im Hitbox-Modus 0 die Vorlage: 0 Octane, 1 Dominus, 2 Plank,
	// 3 Breakout, 4 Hybrid, 5 Merc (Reihenfolge wie BFConfig::HitboxClasses);
	// die Modi 1/2 nutzen fuer alle Autos dieselbe Form.
	// Gibt den Index innerhalb der Arena zurueck oder -1.
	BFROCKETSIM_API int32 AddOctaneCar(int32 ArenaHandle, int32 Team, int32 Slot, int32 HitboxClass = 0);

	// Entfernt das Auto mit dem gegebenen Index aus der Arena. Die Indizes
	// der danach folgenden Autos werden um 1 kleiner.
	BFROCKETSIM_API bool RemoveCar(int32 ArenaHandle, int32 CarIndex);

	BFROCKETSIM_API bool SetCarState(int32 ArenaHandle, int32 CarIndex, const FVector& Position, const FQuat& Rotation,
		const FVector& Velocity = FVector::ZeroVector, const FVector& AngularVelocity = FVector::ZeroVector,
		float Boost = 33.f);

	BFROCKETSIM_API void SetCarInput(int32 ArenaHandle, int32 CarIndex, float Throttle, float Steer,
		float Pitch, float Yaw, float Roll, bool Jump, bool Boost, bool Handbrake);

	// Simuliert `Ticks` Physikschritte (je 1/TickRate Sekunden).
	BFROCKETSIM_API void Step(int32 ArenaHandle, int32 Ticks = 1);

	BFROCKETSIM_API bool GetCarState(int32 ArenaHandle, int32 CarIndex, FBFRSMappedCar& Out);
	// Lokale inverse Traegheit (getInvInertiaDiagLocal) des Bullet-Koerpers
	// - Diagnose/Tests der P11-7-Trägheitskorrektur in Hitbox-Modus 1.
	BFROCKETSIM_API bool GetCarInvInertiaDiag(int32 ArenaHandle, int32 CarIndex, FVector& OutInvInertiaDiag);
	// P12: Diagnose - tatsaechliche Hitbox (config.hitboxSize /
	// config.hitboxPosOffset) des Autos. Rein lesend, keine Physik-Aenderung.
	BFROCKETSIM_API bool GetCarHitbox(int32 ArenaHandle, int32 CarIndex, FVector& OutSize, FVector& OutPosOffset);
	// Raeder der Fahrzeugvorlage als (X, Y, Radius), rein lesend (Tests).
	BFROCKETSIM_API bool GetCarWheels(int32 ArenaHandle, int32 CarIndex, FVector& OutFront, FVector& OutRear);
	// P12e: zusaetzliche Box-Hitbox-Teile (Modus 2 mit Boxen) des Autos
	// (Groesse + Offset in Auto-Lokal-UU), rein lesend (Tests/Debug).
	BFROCKETSIM_API bool GetCarExtraHitboxes(int32 ArenaHandle, int32 CarIndex, TArray<FVector>& OutSizes, TArray<FVector>& OutOffsets);
	// P12g: Huelle-Punkte (Hitbox-Modus 2, konvexe Huelle) in Auto-Lokal-UU,
	// rein lesend (Tests/Debug).
	BFROCKETSIM_API bool GetCarHullPoints(int32 ArenaHandle, int32 CarIndex, TArray<FVector>& OutPoints);
	BFROCKETSIM_API bool GetBallState(int32 ArenaHandle, FBFRSBall& Out);

	// Setzt den Ball-Zustand (RS-Koordinaten, Rotation als FQuat in RS-Achsen).
	BFROCKETSIM_API bool SetBallState(int32 ArenaHandle, const FVector& Position, const FQuat& Rotation,
		const FVector& Velocity = FVector::ZeroVector, const FVector& AngularVelocity = FVector::ZeroVector);

	// Alle Boost-Pads der Arena (RS-Koordinaten). Reihenfolge stabil pro Arena.
	BFROCKETSIM_API bool GetPads(int32 ArenaHandle, TArray<FBFRSBoostPad>& Out);

	// Setzt alle Pads auf aktiv (Cooldown 0).
	BFROCKETSIM_API void ResetPads(int32 ArenaHandle);

	// Ereignisse seit dem letzten Aufruf (Tor/Bump/Demolition ueber
	// RocketSim-Callbacks, PadPickup durch Vorher/Nachher-Vergleich in
	// Step). Leert die Warteschlange.
	BFROCKETSIM_API void ConsumeEvents(int32 ArenaHandle, TArray<FBFRSArenaEvent>& Out);

	BFROCKETSIM_API void DestroyArena(int32 ArenaHandle);
	BFROCKETSIM_API void ResetAll();
}
