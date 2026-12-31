#pragma once
#include "CoreMinimal.h"
#include "BFConfig.h"

class IBFPhysics;

struct FBFInput
{
	float Throttle = 0.f;
	float Steer = 0.f;
	float AirRoll = 0.f;
	// Flugsteuerung (P4, nur gefuellt; Legacy-Physik liest sie noch nicht).
	// Jeweils -1..1. Pitch = Nicken, Yaw = Gieren, Roll = Rollen.
	float Pitch = 0.f;
	float Yaw = 0.f;
	float Roll = 0.f;
	bool Jump = false;
	bool Boost = false;
	bool Drift = false; // zugleich Handbremse/Powerslide
	FBFInput() = default;
	// Kompatibler Alt-Konstruktor: neue Felder spiegeln die Legacy-Felder.
	FBFInput(float T, float S, bool J, bool B, bool D, float AR = 0.f)
		: Throttle(T), Steer(S), AirRoll(AR), Pitch(T), Yaw(S), Roll(AR), Jump(J), Boost(B), Drift(D) {}
	// Neuer Konstruktor mit expliziten Flugsteuerungs-Feldern.
	FBFInput(float T, float S, bool J, bool B, bool D, float AR, float P, float Y, float R)
		: Throttle(T), Steer(S), AirRoll(AR), Pitch(P), Yaw(Y), Roll(R), Jump(J), Boost(B), Drift(D) {}
};

// Eingabe-Achse sanieren (P5b, P4-Auflage): NaN -> 0, sonst auf -1..1 klemmen.
// Wird in Server_SendInput angewandt, damit ein fehlerhafter Client keine
// ungueltigen Werte in die Simulation bringt.
inline float BFClampInputAxis(float Value)
{
	return FMath::IsNaN(Value) ? 0.f : FMath::Clamp(Value, -1.f, 1.f);
}

enum class EBFMatchState : uint8 { Idle = 0, Countdown = 1, Playing = 2, GoalPause = 3, Ended = 4 };

// P7b-Fund 1: Heading (Yaw) aus der Orientierung, stabil bei Flips.
// Die horizontale Vorwaertsprojektion liefert den Yaw exakt fuer
// |Pitch| < 90 Grad (unabhaengig vom Roll). Jenseits der Senkrechten
// (Pitch > 90 Grad) zeigt sie dagegen genau entgegen, und bei
// Pitch ~ +-90 Grad fehlt sie ganz - in beiden Faellen wird
// LastYawDeg gehalten statt um 180 Grad zu springen. Die
// Rechtsachse duerfte nicht als Ersatz dienen: ihre horizontale
// Richtung ist bei Pitch+Roll gekoppelt und liefert falsche Yaws.
inline float BFHeadingYawDeg(const FQuat& Rot, float LastYawDeg)
{
	const FVector Fwd = Rot.RotateVector(FVector(1.f, 0.f, 0.f));
	if (Fwd.X * Fwd.X + Fwd.Y * Fwd.Y > 0.0001f)
	{
		const float Candidate = FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X));
		const FVector CandDir(FMath::Cos(FMath::DegreesToRadians(Candidate)), FMath::Sin(FMath::DegreesToRadians(Candidate)), 0.f);
		const FVector LastDir(FMath::Cos(FMath::DegreesToRadians(LastYawDeg)), FMath::Sin(FMath::DegreesToRadians(LastYawDeg)), 0.f);
		if (CandDir.Dot(LastDir) < 0.f) return LastYawDeg; // Flip: entgegen -> halten
		return Candidate;
	}
	return LastYawDeg; // Vorne vertikal -> halten
}

struct FSimCar
{
	int32 Slot = 0;
	int32 Team = 0; // 0 = Blau, 1 = Orange
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float YawDeg = 0.f;
	float PitchVis = 0.f;
	float RollVis = 0.f;
	// P7b: volle 3D-Orientierung (lokale X = Vorne, Y = Rechts, Z = Hoch)
	// und Winkelgeschwindigkeit in BF-Koordinaten (rad/s). YawDeg/PitchVis/
	// RollVis werden daraus abgeleitet (RocketSim) bzw. daraus abgeleitet
	// (Legacy: Rot aus Yaw/Pitch/Roll), damit beide Darstellungen konsistent sind.
	FQuat Rot = FQuat::Identity;
	FVector AngVel = FVector::ZeroVector;
	void SyncDerivedFromRot()
	{
		const FVector Fwd = Rot.RotateVector(FVector(1.f, 0.f, 0.f));
		const FVector Right = Rot.RotateVector(FVector(0.f, 1.f, 0.f));
		// P7b-Fund 3/5: Euler-Yaw aus der Vorwaertsprojektion. Bei
		// |Pitch| > 90 Grad ist cos(Pitch) < 0, die Projektion zeigt
		// dann entgegen dem Yaw - Vorzeichen-Korrektur ueber
		// R[2][2] = cos(Pitch)*cos(Roll) (Voraussetzung |Roll| < 90 Grad).
		// Bei Pitch ~ +-90 Grad (Gimbal-Lock) ist der Yaw aus der
		// Orientierung allein nicht bestimmbar -> bisherigen Yaw halten.
		if (Fwd.X * Fwd.X + Fwd.Y * Fwd.Y > 0.0001f)
		{
			float Candidate = FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X));
			if (Rot.RotateVector(FVector(0.f, 0.f, 1.f)).Z < 0.f)
			{
				Candidate += Candidate > 0.f ? -180.f : 180.f;
			}
			YawDeg = Candidate;
		}
		PitchVis = FMath::Clamp(Fwd.Z, -0.9f, 0.9f);
		RollVis = FMath::Clamp(-Right.Z, -1.2f, 1.2f);
	}
	void SyncRotFromLegacy()
	{
		Rot = FQuat(FRotator(PitchVis * 57.2958f, YawDeg, RollVis * 57.2958f));
	}
	float Boost = BFConfig::BoostStart;
	bool Grounded = true;
	bool Supersonic = false;
	bool Boosting = false;
	bool Active = true;
	float RespawnTimer = 0.f;
	bool PrevJump = false;
	bool CanDoubleJump = true;
	float SinceFirstJump = 0.f;
	float FlipTimer = 0.f;
	float FlipAxisYaw = 0.f;
	float JumpHoldTimer = 0.f;
	float AirborneLock = 0.f;
	float ShotCooldown = 0.f;
	int32 Goals = 0;
	int32 Shots = 0;
	int32 OwnGoals = 0;
	FVector ContactNormal = FVector(0, 0, 1);
	FVector Forward() const { return FVector(FMath::Cos(FMath::DegreesToRadians(YawDeg)), FMath::Sin(FMath::DegreesToRadians(YawDeg)), 0.f); }
	float Speed() const { return Vel.Size(); }
};

struct FSimPad
{
	FVector Pos = FVector::ZeroVector;
	bool Big = false;
	bool Active = true;
	float Timer = 0.f;
};

struct FSimBall
{
	FVector Pos = FVector(0, 0, BFConfig::BallRadius + 2.f);
	FVector Vel = FVector::ZeroVector;
	FVector AngVel = FVector::ZeroVector;
	FQuat Rot = FQuat::Identity; // P7b: Ball-Orientierung (BF-Achsen)
};

struct FMatchEvent
{
	FString Type;
	int32 Slot = -1;
	int32 Attacker = -1;
	int32 Victim = -1;
	int32 Team = -1;
	float Strength = 0.f;
	FString Name;
	bool OwnGoal = false;
	FVector Pos = FVector::ZeroVector;
};

inline FMatchEvent MakeEvent(const FString& Type, int32 Slot = -1, int32 Attacker = -1, int32 Victim = -1, int32 Team = -1, float Strength = 0.f, const FString& Name = FString(), bool OwnGoal = false, const FVector& Pos = FVector::ZeroVector)
{
	FMatchEvent E; E.Type = Type; E.Slot = Slot; E.Attacker = Attacker; E.Victim = Victim; E.Team = Team; E.Strength = Strength; E.Name = Name; E.OwnGoal = OwnGoal; E.Pos = Pos; return E;
}

// Autoritative, reine Simulationslogik. Laeuft nur auf dem Host (oder lokal offline).
// P6: Bei -physics=rocketsim uebernimmt IBFPhysics (RocketSim-Adapter) Auto,
// Ball, Boost, Pads und Demolition; FBFSim behaelt Uhr, Stand, Ablauf,
// Tor-/Respawn-Logik und Training. Legacy bleibt unveraendert, aber nur
// noch explizit mit -physics=legacy waehlbar (Standard: RocketSim, P10a).
class FBFSim
{
public:
	~FBFSim();
	bool bUseRocketSim = false; // nur lesend fuer Diagnose/GameMode
	// Issue #2: Zerstörung (Demolition) an/aus; false = Kontakte stossen nur an.
	bool bDemolitionEnabled = true;
	int32 TeamSize = 1;
	EBFMatchState State = EBFMatchState::Idle;
	float TimeLeft = BFConfig::MatchTime;
	float Countdown = BFConfig::CountdownTime;
	float GoalPause = 0.f;
	bool Overtime = false;
	bool TimeExpired = false;
	int32 Score[2] = {0, 0};
	int32 Winner = -1;
	int32 Tick = 0;
	bool GoalScored = false;
	bool GoalPendingEnd = false;
	int32 LastTouchSlot = -1;
	int32 LastTouchTeam = -1;
	FString LastGoalName;
	int32 LastGoalTeam = -1;
	bool LastGoalOwnGoal = false;
	FSimBall Ball;
	TArray<FSimCar> Cars;
	TArray<FSimPad> Pads;
	TArray<FString> Names;
	TArray<int32> CarHitboxes; // Hitbox-Klasse je Slot, vor Setup setzen (fehlend = Octane)
	// Training
	bool bTraining = false;
	int32 TrainingMode = 0; // 0 frei, 1 Schuss, 2 Flanke
	int32 TrainingGoals = 0;
	int32 TrainingAttempts = 0;
	int32 TrainingStreak = 0;
	int32 TrainingBestStreak = 0;
	float TrainingBallTimer = 0.f;
	bool TrainingShotDone = false;
	float TrainingShotTimer = 0.f;
	bool bTrainingBallSpawned = false;

	void Setup(int32 InTeamSize, const TArray<FString>& InNames, bool InTraining = false, int32 InTrainingMode = 0);
	// Issue #2: Zerstörung umschalten (vor Setup oder waehrend des Spiels;
	// Legacy prueft das Flag, RocketSim setzt DemoMode NORMAL/DISABLED).
	void SetDemolitionEnabled(bool bEnabled);
	void Start();
	// Anzahl der Autos im aktiven Physik-Backend (0 ohne RocketSim-Backend).
	// Nur fuer Tests / Diagnose (Formatwechsel-Regression).
	int32 PhysicsCarCount() const;
	int32 TeamOf(int32 Slot) const { return Slot < TeamSize ? 0 : 1; }
	int32 PlayerCount() const { return TeamSize * 2; }
	void ResetKickoff();
	// Nur fuer Tests: Zustand setzen und (im RocketSim-Modus) uebergeben.
	void DebugSetBall(const FVector& Pos, const FVector& Vel, const FQuat& Rot = FQuat::Identity, const FVector& AngVel = FVector::ZeroVector);
	// bHasRot: explizit, ob Rot/AngVel übernommen werden (keine Heuristik
	// über Rot/AngVel-Werte mehr). Ohne bHasRot gilt nur YawDeg.
	void DebugSetCar(int32 Slot, const FVector& Pos, float YawDeg, float Boost = 33.f, const FQuat& Rot = FQuat::Identity, const FVector& AngVel = FVector::ZeroVector, bool bHasRot = false);
	// Adapter-Pads (RocketSim) fuer Tests: Positionen + Big-Flag, 34 Eintraege.
	bool QueryAdapterPads(TArray<FVector>& OutPositions, TArray<bool>& OutBig);
	void SpawnTrainingBallPublic();
	static void KickoffPosition(int32 TeamSize, int32 Slot, FVector& OutPos, float& OutYawDeg);
	TArray<FMatchEvent> Step(float Dt, const TArray<FBFInput>& Inputs);

private:
	TSharedPtr<IBFPhysics> Physics;
	void EnsurePhysicsBackend();
	void SyncFromPhysics();
	void SyncPadsFromPhysics();
	void PushCarStateToPhysics(const FSimCar& Car);
	void PushBallStateToPhysics();
	void HandlePhysicsEvents(TArray<FMatchEvent>& Events, bool bTrainingMode);
	void StepPlayingRocketSim(float Dt, const TArray<FBFInput>& Inputs, TArray<FMatchEvent>& Events);
	void StepTrainingRocketSim(float Dt, const TArray<FBFInput>& Inputs, TArray<FMatchEvent>& Events);
	void StepGoalPauseRocketSim(float Dt, TArray<FMatchEvent>& Events);
	void StepCar(FSimCar& Car, const FBFInput& In, float Dt, TArray<FMatchEvent>& Events);
	void StepBall(float Dt, TArray<FMatchEvent>& Events);
	void CarBallCollisions(TArray<FMatchEvent>& Events);
	void CarCarCollisions(TArray<FMatchEvent>& Events);
	void StepPads(float Dt, TArray<FMatchEvent>& Events);
	void StepRespawns(float Dt, TArray<FMatchEvent>& Events);
	void CheckGoal(TArray<FMatchEvent>& Events);
	void CheckTrainingGoal(TArray<FMatchEvent>& Events);
	void FinishRegular(TArray<FMatchEvent>& Events);
	void EndByScore(TArray<FMatchEvent>& Events);
	void RespawnCar(FSimCar& Car);
	bool BallGrounded() const { return Ball.Pos.Z <= BFConfig::BallRadius + 10.f; }
	void SpawnTrainingBall();
	static float EngineAccel(float Vf);
};
