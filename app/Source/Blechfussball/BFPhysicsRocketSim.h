#pragma once
#include "BFPhysics.h"
#include "BFRocketSim.h" // nur UE-Typen (keine RocketSim-Header), Diagnose-Struktur

// P5b - RocketSim-Adapter ueber die schmale BFRS-Schnittstelle (keine
// RocketSim-Header hier). Alle Zustände in BF-Koordinaten.
//
// Koordinaten (drehen, nicht Achsen tauschen):
//   BF.X = RS.Y, BF.Y = -RS.X, BF.Z = RS.Z   (Rotation um -90 Grad um Z)
// gilt fuer Position, Geschwindigkeit und Drehgeschwindigkeit. Die
// Orientierung wird ueber die Basisvektoren umgesetzt: aus RS-Achsen
// (Vorne/Rechts/Hoch) werden BF-Achsen (Vorne/Rechts/Hoch) gebaut, sodass
// lokale X = Vorne, Y = Rechts, Z = Hoch in beiden Systemen gilt.
//
// Eingaben (FBFInput -> RocketSim):
//   Throttle -> throttle, Steer -> steer, Pitch -> pitch, Yaw -> yaw,
//   Roll -> roll, Jump -> jump, Boost -> boost, Drift -> handbrake.
// Vorzeichen-Konvention (Legacy-P4): Pitch +1 = Nase runter/vorwaerts
// (Vorwärtsvektor Z wird negativ), Yaw +1 = nach rechts (Yaw positiv,
// Vorwärtsvektor dreht zu +Y), Roll +1 = rechte Seite tiefer. Steer +1
// dreht wie Legacy nach rechts (YawDeg steigt). Gemessen: RocketSim
// nickt mit pitch=+1 nach oben (Forward.Z=+0.545 nach 0.3 s), daher
// wird Pitch in SetCarInput gespiegelt; Steer/Yaw/Roll sind direkt
// kompatibel (Steer +1 -> Yaw +116.8 Grad, Yaw +1 -> +24.1 Grad,
// Roll +1 -> Right.Z=-0.912).
class FBFPhysicsRocketSim : public IBFPhysics
{
public:
	FBFPhysicsRocketSim() = default;
	~FBFPhysicsRocketSim() override;

	bool Init(FString& OutError) override;
	bool IsInitialized() const override { return bInitialized && ArenaHandle >= 0; }

	bool AddCar(int32 Team, int32 Slot, int32 HitboxClass = 0) override;
	bool RemoveCar(int32 Slot) override;
	int32 RemoveAllCars() override;
	int32 CarCount() const override { return SlotToCarIndex.Num(); }
	void ResetKickoff(const TArray<FBFPhysCarState>& Cars, const FBFPhysBallState& Ball) override;

	void SetCarInput(int32 Slot, const FBFInput& Input) override;
	void Step(float Dt) override;

	bool GetCarState(int32 Slot, FBFPhysCarState& Out) override;
	bool SetCarState(int32 Slot, const FBFPhysCarState& State) override;
	bool GetBallState(FBFPhysBallState& Out) override;
	bool SetBallState(const FBFPhysBallState& State) override;

	bool GetPads(TArray<FBFPhysPadState>& Out) override;
	TArray<FBFPhysEvent> ConsumeEvents() override;
	bool SetDemolitionEnabled(bool bEnabled) override;

	// Diagnose (P10b): effektive MutatorConfig der Arena aus RocketSim
	// lesen (Gravity, Ballmasse/-radius/-drag/-maxspeed, Weltreibung/
	// -restitution, Goal-Schwelle, Car-/Jump-/Boost-Werte). Rein lesend.
	bool GetEffectiveMutatorConfig(BFRS::FBFRSMutatorConfig& Out) const;

private:
	int32 ArenaHandle = -1;
	bool bInitialized = false;
	TMap<int32, int32> SlotToCarIndex; // Slot -> BFRS-Index
	TMap<int32, int32> SlotToTeam;     // Slot -> Team
	TArray<FBFPhysEvent> PendingEvents;
	float StepRemainder = 0.f; // Restübertrag für Step (1/120-s-Schritte)
	bool bGoalLocked = false;  // Tor-Ereignis nur einmal je Überschreitung
	// Auto-Ball-Kontakte je Slot (Episoden, P7a): Erkennung ueber
	// CarState.ballHitInfo.tickCountWhenHit. Der starke Impuls kommt
	// oft erst einige Schritte nach dem ersten Kontakt, darum wird pro
	// Episode Peak-|Delta Ballgeschwindigkeit| gespeichert und das
	// Ereignis einmalig gemeldet, sobald Peak > 100 uu/s.
	struct FBallContactEpisode
	{
		bool bInContact = false;
		uint64_t LastHitTick = 0; // letzter gesehener tickCountWhenHit
		float PeakStrength = 0.f;
		FVector PeakPos = FVector::ZeroVector;
		bool bEmitted = false;
		int32 StepsSinceHit = 0; // Step()-Aufrufe seit erster Sichtung des Ticks
	};
	TMap<int32, FBallContactEpisode> BallContactEpisodes;
};
