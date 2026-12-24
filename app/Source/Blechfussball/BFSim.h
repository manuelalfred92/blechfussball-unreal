#pragma once
#include "CoreMinimal.h"
#include "BFConfig.h"

struct FBFInput
{
	float Throttle = 0.f;
	float Steer = 0.f;
	float AirRoll = 0.f;
	bool Jump = false;
	bool Boost = false;
	bool Drift = false;
	FBFInput() = default;
	FBFInput(float T, float S, bool J, bool B, bool D, float AR = 0.f)
		: Throttle(T), Steer(S), AirRoll(AR), Jump(J), Boost(B), Drift(D) {}
};

enum class EBFMatchState : uint8 { Idle = 0, Countdown = 1, Playing = 2, GoalPause = 3, Ended = 4 };

struct FSimCar
{
	int32 Slot = 0;
	int32 Team = 0; // 0 = Blau, 1 = Orange
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float YawDeg = 0.f;
	float PitchVis = 0.f;
	float RollVis = 0.f;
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
class FBFSim
{
public:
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
	void Start();
	int32 TeamOf(int32 Slot) const { return Slot < TeamSize ? 0 : 1; }
	int32 PlayerCount() const { return TeamSize * 2; }
	void ResetKickoff();
	void SpawnTrainingBallPublic();
	static void KickoffPosition(int32 TeamSize, int32 Slot, FVector& OutPos, float& OutYawDeg);
	TArray<FMatchEvent> Step(float Dt, const TArray<FBFInput>& Inputs);

private:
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
