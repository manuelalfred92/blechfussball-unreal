#include "BFSim.h"
#include "BFPhysics.h"
#include "BFPhysicsRocketSim.h"

using namespace BFConfig;

FBFSim::~FBFSim() = default;

int32 FBFSim::PhysicsCarCount() const { return Physics.IsValid() ? Physics->CarCount() : 0; }

void FBFSim::SetDemolitionEnabled(bool bEnabled)
{
	bDemolitionEnabled = bEnabled;
	if (Physics.IsValid()) Physics->SetDemolitionEnabled(bEnabled);
}

static float MoveToward(float Current, float Target, float MaxDelta)
{
	if (Current < Target) return FMath::Min(Current + MaxDelta, Target);
	if (Current > Target) return FMath::Max(Current - MaxDelta, Target);
	return Current;
}

static FBFInput NeutralInput() { return FBFInput(); }

void FBFSim::Setup(int32 InTeamSize, const TArray<FString>& InNames, bool InTraining, int32 InTrainingMode)
{
	TeamSize = FMath::Clamp(InTeamSize, 1, 4);
	Names = InNames;
	bTraining = InTraining;
	TrainingMode = InTrainingMode;
	Cars.Reset();
	for (int32 i = 0; i < PlayerCount(); ++i)
	{
		FSimCar Car;
		Car.Slot = i;
		Car.Team = TeamOf(i);
		Cars.Add(Car);
	}
	Pads.Reset();
	// P11-6: gemeinsame Quelle BFConfig::BoostPadDefs (6 grosse + 28 kleine,
	// Reihenfolge wie bisher) - Legacy, RocketSim-Custom-Pads und Visuals
	// zeigen dieselben Positionen.
	for (int32 i = 0; i < BoostPadCount; ++i)
	{
		FSimPad P; P.Pos = FVector(BoostPadDefs[i].X, BoostPadDefs[i].Y, 0.f);
		P.Big = BoostPadDefs[i].Big; P.Active = true; Pads.Add(P);
	}
	EnsurePhysicsBackend();
	ResetKickoff();
	State = EBFMatchState::Countdown;
	Countdown = CountdownTime;
}

void FBFSim::Start()
{
	Score[0] = Score[1] = 0;
	Overtime = false; TimeExpired = false; GoalPendingEnd = false; Winner = -1;
	LastTouchSlot = -1; LastTouchTeam = -1; LastGoalName.Reset(); LastGoalTeam = -1;
	TrainingGoals = TrainingAttempts = TrainingStreak = TrainingBestStreak = 0;
	TrainingBallTimer = 0.f; TrainingShotDone = false; TrainingShotTimer = 0.f; bTrainingBallSpawned = false;
	TimeLeft = MatchTime; Tick = 0;
	for (auto& C : Cars) { C.Goals = C.Shots = C.OwnGoals = 0; }
	ResetKickoff();
	State = EBFMatchState::Countdown;
	Countdown = CountdownTime;
	if (bTraining) { State = EBFMatchState::Playing; if (TrainingMode != 0) SpawnTrainingBall(); }
}

void FBFSim::KickoffPosition(int32 TS, int32 Slot, FVector& OutPos, float& OutYawDeg)
{
	// P11-6: gemeinsame Quelle BFConfig::KickoffPosition (Basis mal 1,15).
	BFConfig::KickoffPosition(TS, Slot, OutPos, OutYawDeg);
}

void FBFSim::ResetKickoff()
{
	GoalScored = false; TimeExpired = false; GoalPendingEnd = false;
	LastTouchSlot = -1; LastTouchTeam = -1;
	for (auto& P : Pads) { P.Active = true; P.Timer = 0.f; }
	for (auto& C : Cars)
	{
		FVector P; float Y;
		KickoffPosition(TeamSize, C.Slot, P, Y);
		C.Pos = P; C.Vel = FVector::ZeroVector; C.YawDeg = Y;
		C.PitchVis = 0; C.RollVis = 0; C.Rot = FQuat(FRotator(0.f, Y, 0.f)); C.AngVel = FVector::ZeroVector; C.Boost = BoostStart;
		C.Grounded = true; C.Supersonic = false; C.Boosting = false;
		C.Active = true; C.RespawnTimer = 0; C.PrevJump = false; C.CanDoubleJump = true;
		C.SinceFirstJump = 0; C.FlipTimer = 0; C.JumpHoldTimer = 0; C.AirborneLock = 0; C.ShotCooldown = 0;
		C.ContactNormal = FVector(0,0,1);
	}
	Ball.Pos = FVector(0, 0, BallRadius + 2.f);
	Ball.Vel = FVector::ZeroVector;
	Ball.AngVel = FVector::ZeroVector;
	Ball.Rot = FQuat::Identity;
	if (bUseRocketSim && Physics.IsValid())
	{
		TArray<FBFPhysCarState> CarStates;
		for (const FSimCar& C : Cars)
		{
			FVector P; float Y;
			KickoffPosition(TeamSize, C.Slot, P, Y);
			FBFPhysCarState S;
			S.Slot = C.Slot; S.Team = C.Team; S.Pos = P;
			S.Rot = FQuat(FRotator(0.f, Y, 0.f));
			S.Vel = FVector::ZeroVector; S.AngVel = FVector::ZeroVector;
			S.Boost = BoostStart;
			CarStates.Add(S);
		}
		FBFPhysBallState B;
		B.Pos = Ball.Pos; B.Rot = FQuat::Identity; B.Vel = FVector::ZeroVector; B.AngVel = FVector::ZeroVector;
		Physics->ResetKickoff(CarStates, B); // leert auch die Ereignis-Warteschlange
		SyncFromPhysics(); // Pads per Koordinaten + Zustands-Rueckschreibung
	}
}

float FBFSim::EngineAccel(float Vf)
{
	float A = FMath::Abs(Vf);
	if (A <= EngineSpeedFull) return EngineAccel0 + (EngineAccel14 - EngineAccel0) * (A / EngineSpeedFull);
	if (A < MaxSpeed) return EngineAccel14 * (MaxSpeed - A) / (MaxSpeed - EngineSpeedFull);
	return 0.f;
}

TArray<FMatchEvent> FBFSim::Step(float Dt, const TArray<FBFInput>& Inputs)
{
	TArray<FMatchEvent> Events;
	Tick++;
	if (bUseRocketSim && Physics.IsValid())
	{
		for (FSimCar& C : Cars) if (C.ShotCooldown > 0.f) C.ShotCooldown = FMath::Max(0.f, C.ShotCooldown - Dt);
		if (bTraining) StepTrainingRocketSim(Dt, Inputs, Events);
		else if (State == EBFMatchState::Countdown)
		{
			Countdown -= Dt;
			if (Countdown <= 0.f) { Countdown = 0.f; State = EBFMatchState::Playing; Events.Add(MakeEvent(TEXT("go"))); }
		}
		else if (State == EBFMatchState::Playing) StepPlayingRocketSim(Dt, Inputs, Events);
		else if (State == EBFMatchState::GoalPause) StepGoalPauseRocketSim(Dt, Events);
		return Events;
	}
	if (bTraining)
	{
		// Nur das erste Fahrzeug ist menschlich/bot-gesteuert, die uebrigen bleiben geparkt.
		for (auto& C : Cars)
		{
			if (C.Slot == 0) StepCar(C, Inputs.IsValidIndex(0) ? Inputs[0] : NeutralInput(), Dt, Events);
			else { C.Vel = FVector::ZeroVector; }
		}
		StepBall(Dt, Events);
		CarBallCollisions(Events);
		StepPads(Dt, Events);
		if (TrainingBallTimer > 0.f)
		{
			TrainingBallTimer -= Dt;
			if (TrainingBallTimer <= 0.f)
			{
				if (TrainingMode == 0) { Ball.Pos = FVector(0,0,BallRadius+2.f); Ball.Vel = FVector::ZeroVector; TrainingShotDone = false; }
				else SpawnTrainingBall();
			}
		}
		if (TrainingMode != 0 && !TrainingShotDone)
		{
			TrainingShotTimer += Dt;
			bool Missed = false;
			if (TrainingMode == 1 && (TrainingShotTimer > 12.f || (TrainingShotTimer > 2.5f && Ball.Pos.Z <= BallRadius + 10.f && Ball.Vel.Size() < 120.f))) Missed = true;
			if (TrainingMode == 2 && (TrainingShotTimer > 14.f || (TrainingShotTimer > 3.f && Ball.Pos.Z <= BallRadius + 10.f && Ball.Vel.Size() < 120.f))) Missed = true;
			if (Missed)
			{
				TrainingShotDone = true; TrainingAttempts++; TrainingStreak = 0; TrainingBallTimer = 0.7f;
				Events.Add(MakeEvent(TEXT("miss"), 0));
			}
		}
		CheckTrainingGoal(Events);
		return Events;
	}
	if (State == EBFMatchState::Countdown)
	{
		Countdown -= Dt;
		if (Countdown <= 0.f) { Countdown = 0.f; State = EBFMatchState::Playing; Events.Add(MakeEvent(TEXT("go"))); }
	}
	else if (State == EBFMatchState::Playing)
	{
		if (!Overtime)
		{
			TimeLeft -= Dt;
			if (TimeLeft <= 0.f)
			{
				TimeLeft = 0.f;
				if (BallGrounded()) FinishRegular(Events);
				else TimeExpired = true;
			}
		}
		if (State == EBFMatchState::Playing && TimeExpired && BallGrounded()) FinishRegular(Events);
		if (State == EBFMatchState::Playing)
		{
			for (int32 i = 0; i < Cars.Num(); ++i)
				StepCar(Cars[i], Inputs.IsValidIndex(i) ? Inputs[i] : NeutralInput(), Dt, Events);
			StepBall(Dt, Events);
			CarBallCollisions(Events);
			CarCarCollisions(Events);
			StepPads(Dt, Events);
			StepRespawns(Dt, Events);
			CheckGoal(Events);
		}
	}
	else if (State == EBFMatchState::GoalPause)
	{
		GoalPause -= Dt;
		StepBall(Dt, Events);
		if (GoalPause <= 0.f)
		{
			GoalPause = 0.f;
			if (GoalPendingEnd) { GoalPendingEnd = false; EndByScore(Events); }
			else { ResetKickoff(); State = EBFMatchState::Countdown; Countdown = CountdownTime; }
		}
	}
	return Events;
}

void FBFSim::EnsurePhysicsBackend()
{
	if (GetBFPhysicsBackend() != EBFPhysBackend::RocketSim)
	{
		Physics.Reset();
		bUseRocketSim = false;
		return;
	}
	if (!Physics.IsValid())
	{
		Physics = MakeShared<FBFPhysicsRocketSim>();
		FString Err;
		if (!Physics->Init(Err))
		{
			UE_LOG(LogTemp, Error, TEXT("FBFSim: RocketSim-Init fehlgeschlagen (%s) - Legacy-Fallback"), *Err);
			Physics.Reset();
			bUseRocketSim = false;
			return;
		}
	}
	// Alle vorhandenen Autos entfernen (Formatwechsel: Autos aus einem
	// groesseren vorherigen Format duerfen nicht ueberleben).
	Physics->RemoveAllCars();
	bUseRocketSim = true;
	for (const FSimCar& C : Cars)
	{
		if (!Physics->AddCar(C.Team, C.Slot, CarHitboxes.IsValidIndex(C.Slot) ? CarHitboxes[C.Slot] : 0))
		{
			UE_LOG(LogTemp, Error, TEXT("FBFSim: AddCar Slot %d fehlgeschlagen - Legacy-Fallback"), C.Slot);
			Physics.Reset();
			bUseRocketSim = false;
			return;
		}
	}
	// Issue #2: gewaehlte Zerstoerungs-Option auf die Arena uebernehmen.
	Physics->SetDemolitionEnabled(bDemolitionEnabled);
}

void FBFSim::SyncFromPhysics()
{
	if (!Physics.IsValid()) return;
	for (FSimCar& C : Cars)
	{
		if (!C.Active) continue; // Demoed: FBFSim-Timer steuert, keine Rueckschreibung
		FBFPhysCarState S;
		if (!Physics->GetCarState(C.Slot, S)) continue;
		C.Pos = S.Pos; C.Vel = S.Vel; C.Boost = S.Boost;
		C.Grounded = S.bGrounded; C.Supersonic = S.bSupersonic; C.Boosting = S.bBoosting;
		C.Rot = S.Rot; C.AngVel = S.AngVel;
		C.SyncDerivedFromRot(); // YawDeg/PitchVis/RollVis aus Rot (Legacy-Zeichen)
	}
	FBFPhysBallState B;
	if (Physics->GetBallState(B)) { Ball.Pos = B.Pos; Ball.Vel = B.Vel; Ball.AngVel = B.AngVel; Ball.Rot = B.Rot; }
	SyncPadsFromPhysics();
}

void FBFSim::SyncPadsFromPhysics()
{
	if (!Physics.IsValid()) return;
	TArray<FBFPhysPadState> AdapterPads;
	if (!Physics->GetPads(AdapterPads)) return;
	// Pads werden per Koordinaten zugeordnet (Toleranz 5 uu), nicht per
	// Index: RocketSim liefert 6 gross + 28 klein, FBFSim ebenfalls
	// 6 gross + 28 klein (Reihenfolge darf nicht vorausgesetzt werden).
	for (FSimPad& P : Pads)
	{
		for (const FBFPhysPadState& AP : AdapterPads)
		{
			if (FVector(AP.Pos.X - P.Pos.X, AP.Pos.Y - P.Pos.Y, 0.f).Size() <= 5.f)
			{
				P.Active = AP.bActive;
				P.Timer = AP.Cooldown;
				break;
			}
		}
	}
}

void FBFSim::PushCarStateToPhysics(const FSimCar& Car)
{
	if (!Physics.IsValid()) return;
	FBFPhysCarState S;
	S.Slot = Car.Slot; S.Team = Car.Team; S.Pos = Car.Pos;
	S.Rot = Car.Rot; S.Vel = Car.Vel; S.AngVel = Car.AngVel; S.Boost = Car.Boost;
	Physics->SetCarState(Car.Slot, S);
}

void FBFSim::PushBallStateToPhysics()
{
	if (!Physics.IsValid()) return;
	FBFPhysBallState B;
	B.Pos = Ball.Pos; B.Rot = Ball.Rot; B.Vel = Ball.Vel; B.AngVel = Ball.AngVel;
	Physics->SetBallState(B);
}

void FBFSim::HandlePhysicsEvents(TArray<FMatchEvent>& Events, bool bTrainingMode)
{
	if (!Physics.IsValid()) return;
	for (const FBFPhysEvent& Ev : Physics->ConsumeEvents())
	{
		switch (Ev.Type)
		{
		case EBFPhysEventType::BallHit:
			if (Cars.IsValidIndex(Ev.Slot))
			{
				LastTouchSlot = Ev.Slot;
				LastTouchTeam = Cars[Ev.Slot].Team;
				// Einheit angleichen: Der Adapter liefert Ev.Strength als Peak
				// von |Delta Ballgeschwindigkeit| in uu/s (FBPhysicsRocketSim::Step),
				// Legacy (CarBallCollisions) dagegen den Impuls
				// J = -(1 + 0.65) * Vn / (1/BallMass + 1/CarMass) in Masse*uu/s.
				// Hier wird der Adapter-Wert mit der Ballmasse in dieselbe
				// Impuls-Einheit ueberfuehrt, damit ABFGameMode::HandleEvents
				// fuer beide Backends eine einzige Schwelle/Skala nutzen kann.
				const float HitImpulse = Ev.Strength * BFConfig::BallMass;
				Events.Add(MakeEvent(TEXT("hit"), Ev.Slot, -1, -1, -1, HitImpulse, FString(), false, Ev.Pos));
				FSimCar& C = Cars[Ev.Slot];
				// P7a-6: Waerend der Torpause keine Shots zaehlen (nur Treffer-Ereignis).
				if (State != EBFMatchState::Playing && !bTrainingMode) { /* nur Hit-Ereignis */ }
				else if (C.ShotCooldown <= 0.f && C.Speed() > 600.f)
				{
					const bool Toward = (C.Team == 0 && Ball.Vel.X > 1200.f) || (C.Team == 1 && Ball.Vel.X < -1200.f);
					if (Toward) { C.Shots++; C.ShotCooldown = 0.6f; }
				}
			}
			break;
		case EBFPhysEventType::Goal:
		{
			if (bTrainingMode || GoalScored || (Ev.Team != 0 && Ev.Team != 1)) break;
			GoalScored = true;
			Score[Ev.Team]++;
			bool OwnGoal = false;
			if (LastTouchSlot >= 0 && LastTouchSlot < Cars.Num())
			{
				if (Cars[LastTouchSlot].Team == Ev.Team) Cars[LastTouchSlot].Goals++;
				else { OwnGoal = true; Cars[LastTouchSlot].OwnGoals++; }
			}
			LastGoalTeam = Ev.Team; LastGoalOwnGoal = OwnGoal;
			LastGoalName = (LastTouchSlot >= 0 && LastTouchSlot < Names.Num() && !Names[LastTouchSlot].IsEmpty()) ? Names[LastTouchSlot] : TEXT("Unbekannt");
			Events.Add(MakeEvent(TEXT("goal"), LastTouchSlot, -1, -1, Ev.Team, 0.f, LastGoalName, OwnGoal, Ev.Pos));
			State = EBFMatchState::GoalPause;
			GoalPause = GoalPauseTime;
			GoalPendingEnd = Overtime || TimeExpired || TimeLeft <= 0.f;
			break;
		}
		case EBFPhysEventType::Demolition:
			if (Cars.IsValidIndex(Ev.OtherSlot) && Cars[Ev.OtherSlot].Active)
			{
				FSimCar& Victim = Cars[Ev.OtherSlot];
				Victim.RespawnTimer = RespawnTime; Victim.Active = false; Victim.Vel = FVector::ZeroVector;
				Events.Add(MakeEvent(TEXT("demolition"), -1, Ev.Slot, Ev.OtherSlot, -1, 0.f, FString(), false, Ev.Pos.SizeSquared() > 0.01f ? Ev.Pos : Victim.Pos));
			}
			break;
		case EBFPhysEventType::Bump:
			Events.Add(MakeEvent(TEXT("bump"), Ev.Slot, Ev.Slot, Ev.OtherSlot, -1, Ev.Strength, FString(), false, Ev.Pos));
			break;
		case EBFPhysEventType::PadPickup:
		{
			FVector Pos = Ev.Pos;
			if (Physics.IsValid() && Ev.PadIndex >= 0)
			{
				TArray<FBFPhysPadState> AdapterPads;
				if (Physics->GetPads(AdapterPads) && AdapterPads.IsValidIndex(Ev.PadIndex)) Pos = AdapterPads[Ev.PadIndex].Pos;
			}
			Events.Add(MakeEvent(TEXT("pickup"), Ev.Slot, -1, -1, -1, 0.f, FString(), false, Pos));
			break;
		}
		}
	}
}

void FBFSim::StepPlayingRocketSim(float Dt, const TArray<FBFInput>& Inputs, TArray<FMatchEvent>& Events)
{
	if (!Overtime)
	{
		TimeLeft -= Dt;
		if (TimeLeft <= 0.f)
		{
			TimeLeft = 0.f;
			if (BallGrounded()) FinishRegular(Events);
			else TimeExpired = true;
		}
	}
	if (State == EBFMatchState::Playing && TimeExpired && BallGrounded()) FinishRegular(Events);
	if (State != EBFMatchState::Playing) return;
	for (int32 i = 0; i < Cars.Num(); ++i)
		Physics->SetCarInput(Cars[i].Slot, Cars[i].Active ? (Inputs.IsValidIndex(i) ? Inputs[i] : NeutralInput()) : NeutralInput());
	Physics->Step(Dt);
	SyncFromPhysics();
	HandlePhysicsEvents(Events, false);
	StepRespawns(Dt, Events);
}

void FBFSim::StepTrainingRocketSim(float Dt, const TArray<FBFInput>& Inputs, TArray<FMatchEvent>& Events)
{
	// Nur Slot 0 ist gesteuert; die zweite Karosserie bleibt neutral geparkt.
	for (int32 i = 0; i < Cars.Num(); ++i)
		Physics->SetCarInput(Cars[i].Slot, i == 0 ? (Inputs.IsValidIndex(0) ? Inputs[0] : NeutralInput()) : NeutralInput());
	Physics->Step(Dt);
	SyncFromPhysics();
	HandlePhysicsEvents(Events, true);
	if (TrainingBallTimer > 0.f)
	{
		TrainingBallTimer -= Dt;
		if (TrainingBallTimer <= 0.f)
		{
			if (TrainingMode == 0) { Ball.Pos = FVector(0, 0, BallRadius + 2.f); Ball.Vel = FVector::ZeroVector; Ball.AngVel = FVector::ZeroVector; PushBallStateToPhysics(); TrainingShotDone = false; }
			else SpawnTrainingBall();
		}
	}
	if (TrainingMode != 0 && !TrainingShotDone)
	{
		TrainingShotTimer += Dt;
		bool Missed = false;
		if (TrainingMode == 1 && (TrainingShotTimer > 12.f || (TrainingShotTimer > 2.5f && Ball.Pos.Z <= BallRadius + 10.f && Ball.Vel.Size() < 120.f))) Missed = true;
		if (TrainingMode == 2 && (TrainingShotTimer > 14.f || (TrainingShotTimer > 3.f && Ball.Pos.Z <= BallRadius + 10.f && Ball.Vel.Size() < 120.f))) Missed = true;
		if (Missed)
		{
			TrainingShotDone = true; TrainingAttempts++; TrainingStreak = 0; TrainingBallTimer = 0.7f;
			Events.Add(MakeEvent(TEXT("miss"), 0));
		}
	}
	CheckTrainingGoal(Events);
}

void FBFSim::DebugSetBall(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel)
{
	Ball.Pos = Pos; Ball.Vel = Vel; Ball.Rot = Rot; Ball.AngVel = AngVel;
	if (bUseRocketSim) PushBallStateToPhysics();
}

void FBFSim::DebugSetCar(int32 Slot, const FVector& Pos, float YawDeg, float Boost, const FQuat& Rot, const FVector& AngVel, bool bHasRot)
{
	if (!Cars.IsValidIndex(Slot)) return;
	Cars[Slot].Pos = Pos; Cars[Slot].Vel = FVector::ZeroVector;
	if (bHasRot)
	{
		Cars[Slot].Rot = Rot; Cars[Slot].AngVel = AngVel;
		Cars[Slot].SyncDerivedFromRot(); // YawDeg aus Rot
	}
	else
	{
		Cars[Slot].YawDeg = YawDeg; Cars[Slot].PitchVis = 0; Cars[Slot].RollVis = 0;
		Cars[Slot].SyncRotFromLegacy(); Cars[Slot].AngVel = AngVel;
	}
	Cars[Slot].Boost = Boost; Cars[Slot].Active = true; Cars[Slot].RespawnTimer = 0.f;
	if (bUseRocketSim) PushCarStateToPhysics(Cars[Slot]);
}

bool FBFSim::QueryAdapterPads(TArray<FVector>& OutPositions, TArray<bool>& OutBig)
{
	if (!Physics.IsValid()) return false;
	TArray<FBFPhysPadState> AdapterPads;
	if (!Physics->GetPads(AdapterPads)) return false;
	OutPositions.Reset(); OutBig.Reset();
	for (const FBFPhysPadState& P : AdapterPads) { OutPositions.Add(P.Pos); OutBig.Add(P.bBig); }
	return true;
}

void FBFSim::StepGoalPauseRocketSim(float Dt, TArray<FMatchEvent>& Events)
{
	GoalPause -= Dt;
	for (const FSimCar& C : Cars) Physics->SetCarInput(C.Slot, NeutralInput());
	Physics->Step(Dt);
	SyncFromPhysics();
	HandlePhysicsEvents(Events, false); // Demolitions waehrend der Torpause werten (Tor doppelt via GoalScored/bGoalLocked ausgeschlossen)
	StepRespawns(Dt, Events);
	if (GoalPause <= 0.f)
	{
		GoalPause = 0.f;
		if (GoalPendingEnd) { GoalPendingEnd = false; EndByScore(Events); }
		else { ResetKickoff(); State = EBFMatchState::Countdown; Countdown = CountdownTime; }
	}
}

void FBFSim::StepCar(FSimCar& C, const FBFInput& In, float Dt, TArray<FMatchEvent>& Events)
{
	if (!C.Active || C.RespawnTimer > 0.f) { C.Boosting = false; return; }
	float Throttle = FMath::Clamp(In.Throttle, -1.f, 1.f);
	float Steer = FMath::Clamp(In.Steer, -1.f, 1.f);
	float AirRoll = FMath::Clamp(In.AirRoll, -1.f, 1.f);
	bool JumpPressed = In.Jump && !C.PrevJump;
	C.PrevJump = In.Jump;
	C.Boosting = false;
	if (C.AirborneLock > 0.f) C.AirborneLock -= Dt;
	if (C.ShotCooldown > 0.f) C.ShotCooldown -= Dt;
	if (!C.Grounded) C.SinceFirstJump += Dt;

	// Kontaktflaeche bestimmen (Boden, Decke, Waende)
	FVector Normal = C.ContactNormal;
	float dFloor = C.Pos.Z - CarRestOffset;
	float dCeil = (FieldHeight - CarRestOffset) - C.Pos.Z;
	float dWallX = (FieldHalfLength - 60.f) - FMath::Abs(C.Pos.X);
	float dWallY = (FieldHalfWidth - 60.f) - FMath::Abs(C.Pos.Y);
	float MinD = dFloor; Normal = FVector(0,0,1);
	if (dCeil < MinD) { MinD = dCeil; Normal = FVector(0,0,-1); }
	if (dWallX < MinD) { MinD = dWallX; Normal = FVector(-FMath::Sign(C.Pos.X), 0, 0); }
	if (dWallY < MinD) { MinD = dWallY; Normal = FVector(0, -FMath::Sign(C.Pos.Y), 0); }
	bool Contact = MinD <= 30.f;
	C.ContactNormal = Normal;
	if (Contact) C.Grounded = true;
	else if (C.Pos.Z > CarRestOffset + 30.f && FMath::Abs(C.Pos.X) < FieldHalfLength - 90.f && FMath::Abs(C.Pos.Y) < FieldHalfWidth - 90.f) C.Grounded = false;

	FVector Fwd = C.Forward();
	FVector FwdTangent = Fwd - Normal * Fwd.Dot(Normal);
	if (FwdTangent.SizeSquared() > 0.01f) Fwd = FwdTangent.GetSafeNormal();
	else Fwd = FVector(C.Forward().X, C.Forward().Y, 0).GetSafeNormal();
	FVector Right = FVector(-Fwd.Y, Fwd.X, 0).GetSafeNormal();

	if (C.Grounded)
	{
		float Vf = C.Vel.Dot(Fwd);
		float Vr = C.Vel.Dot(Right);
		if (FMath::Abs(Steer) > 0.01f)
		{
			float SpeedFactor = FMath::Clamp(FMath::Abs(Vf) / 800.f, 0.25f, 1.f);
			float DirSign = Vf >= -50.f ? 1.f : -1.f;
			C.YawDeg += Steer * 149.6f * SpeedFactor * DirSign * Dt; // 2.6 rad/s in Grad/s
			Fwd = C.Forward(); FwdTangent = Fwd - Normal * Fwd.Dot(Normal);
			if (FwdTangent.SizeSquared() > 0.01f) Fwd = FwdTangent.GetSafeNormal();
			Right = FVector(-Fwd.Y, Fwd.X, 0).GetSafeNormal();
			Vf = C.Vel.Dot(Fwd); Vr = C.Vel.Dot(Right);
		}
		if (Throttle > 0.01f)
		{
			if (Vf < -50.f) Vf = MoveToward(Vf, 0.f, BrakeAccel * Throttle * Dt);
			else if (Vf < MaxSpeed) Vf = FMath::Min(Vf + EngineAccel(Vf) * Throttle * Dt, MaxSpeed);
		}
		else if (Throttle < -0.01f)
		{
			if (Vf > 50.f) Vf = MoveToward(Vf, 0.f, BrakeAccel * (-Throttle) * Dt);
			else Vf = FMath::Max(Vf - EngineAccel(-Vf) * 0.7f * (-Throttle) * Dt, -ReverseMax);
		}
		else Vf = MoveToward(Vf, 0.f, CoastDecel * Dt);
		if (In.Boost && C.Boost > 0.f)
		{
			C.Boost = FMath::Max(0.f, C.Boost - BoostConsume * Dt);
			C.Boosting = true;
			Vf = FMath::Min(Vf + BoostAccelGround * Dt, BoostMaxSpeed);
		}
		float Cap = C.Boosting ? BoostMaxSpeed : MaxSpeed;
		if (Vf > Cap) Vf = MoveToward(Vf, Cap, 600.f * Dt);
		float Grip = In.Drift ? 1.2f : 8.f;
		Vr *= FMath::Exp(-Grip * Dt);
		C.Vel = Fwd * Vf + Right * Vr + Normal * (C.Vel.Dot(Normal) < 0.f ? 0.f : C.Vel.Dot(Normal));
		if (C.Vel.Dot(Normal) < 0.f) C.Vel -= Normal * C.Vel.Dot(Normal);
		if (JumpPressed)
		{
			C.Vel += Normal * JumpImpulse;
			C.Grounded = false;
			C.CanDoubleJump = true;
			C.JumpHoldTimer = JumpHoldTime;
			C.SinceFirstJump = 0.f;
			C.AirborneLock = 0.15f;
			Events.Add(MakeEvent(TEXT("jump"), C.Slot));
		}
	}
	else
	{
		if (FMath::Abs(Steer) > 0.01f) C.YawDeg += Steer * 3.2f * 57.2958f * Dt; // Luft-Yaw 3,2 rad/s
		C.PitchVis = FMath::Clamp(C.PitchVis - Throttle * 2.2f * Dt, -0.9f, 0.9f);
		C.RollVis = FMath::Clamp(C.RollVis + AirRoll * 4.f * Dt, -1.2f, 1.2f);
		if (JumpPressed && C.CanDoubleJump && C.SinceFirstJump <= DoubleJumpMaxDelay)
		{
			C.CanDoubleJump = false;
			if (FMath::Abs(Throttle) > 0.2f || FMath::Abs(Steer) > 0.2f)
			{
				FVector FlipDir = Fwd * Throttle + Right * Steer;
				FlipDir.Z += 0.5f;
				FlipDir = FlipDir.GetSafeNormal();
				float Imp = (Throttle < -0.2f && FMath::Abs(Throttle) >= FMath::Abs(Steer)) ? FlipImpulseBack : FlipImpulse;
				C.Vel += FlipDir * Imp;
				C.FlipTimer = FlipTime;
				Events.Add(MakeEvent(TEXT("jump"), C.Slot));
			}
			else
			{
				C.Vel += FVector(0,0,1) * 291.667f;
				Events.Add(MakeEvent(TEXT("jump"), C.Slot));
			}
		}
		if (In.Boost && C.Boost > 0.f)
		{
			C.Boost = FMath::Max(0.f, C.Boost - BoostConsume * Dt);
			C.Boosting = true;
			C.Vel += Fwd * BoostAccelAir * Dt;
			if (C.Vel.Size() > BoostMaxSpeed) C.Vel = C.Vel.GetSafeNormal() * BoostMaxSpeed;
		}
		C.Vel.Z -= CarGravity * Dt;
		if (C.FlipTimer > 0.f) C.FlipTimer -= Dt;
	}
	// Schwerkraft gegen die Kontaktflaeche (Wand-/Deckengravitation)
	if (C.Grounded) C.Vel += (-Normal) * CarGravity * Dt * 0.0f; // Traktion haelt am Boden; keine zusaetzliche Fallbeschleunigung
	else if (!C.Grounded && C.AirborneLock <= 0.f) { /* bereits in Luftzweig */ }

	C.Pos += C.Vel * Dt;

	// Flaechen klemmen
	float PrevZ = C.Pos.Z;
	C.Pos.Z = FMath::Clamp(C.Pos.Z, CarRestOffset, FieldHeight - CarRestOffset);
	if (C.Pos.Z <= CarRestOffset + 0.1f && !C.Grounded && C.Vel.Z < -700.f) Events.Add(MakeEvent(TEXT("land"), C.Slot));
	if (C.Pos.Z <= CarRestOffset + 0.1f) { C.Grounded = true; if (C.Vel.Z < 0) C.Vel.Z = 0; C.PitchVis = 0; C.RollVis = 0; C.CanDoubleJump = true; }
	else if (C.Pos.Z < FieldHeight - CarRestOffset - 0.1f) C.Grounded = false;
	float MaxX = FieldHalfLength - 60.f, MaxY = FieldHalfWidth - 60.f;
	if (C.Pos.X > MaxX) { C.Pos.X = MaxX; if (C.Vel.X > 0) C.Vel.X *= -0.3f; }
	if (C.Pos.X < -MaxX) { C.Pos.X = -MaxX; if (C.Vel.X < 0) C.Vel.X *= -0.3f; }
	if (C.Pos.Y > MaxY) { C.Pos.Y = MaxY; if (C.Vel.Y > 0) C.Vel.Y *= -0.3f; }
	if (C.Pos.Y < -MaxY) { C.Pos.Y = -MaxY; if (C.Vel.Y < 0) C.Vel.Y *= -0.3f; }
	float CornerLimit = CornerSum - 60.f;
	if (FMath::Abs(C.Pos.X) + FMath::Abs(C.Pos.Y) > CornerLimit)
	{
		FVector N = FVector(FMath::Sign(C.Pos.X), FMath::Sign(C.Pos.Y), 0).GetSafeNormal();
		float Pen = (FMath::Abs(C.Pos.X) + FMath::Abs(C.Pos.Y) - CornerLimit) / 1.4142f;
		C.Pos -= N * Pen;
		float Vn = C.Vel.Dot(N);
		if (Vn > 0.f) C.Vel -= N * Vn * 1.3f;
	}
	if (C.FlipTimer <= 0.f) { C.PitchVis = FMath::Lerp(C.PitchVis, 0.f, Dt * 6.f); }
	float Sp = C.Vel.Size();
	if (Sp > BoostMaxSpeed) C.Vel = C.Vel.GetSafeNormal() * BoostMaxSpeed;
	C.Supersonic = Sp >= SupersonicSpeed;
	(void)PrevZ;
	// P7b: Legacy-Orientierung aus Yaw/PitchVis/RollVis ableiten (identisch zur
	// bisherigen Actor-Darstellung); AngVel in Karosserieachsen (lokal
	// X=Vorne, Y=Rechts, Z=Hoch): Roll um X, Pitch um Y, Yaw um Z.
	C.AngVel = C.Grounded ? FVector::ZeroVector : FVector(AirRoll * 4.f, -Throttle * 2.2f, Steer * 3.2f);
	C.SyncRotFromLegacy();
}

void FBFSim::StepBall(float Dt, TArray<FMatchEvent>& Events)
{
	(void)Events;
	// Luftwiderstand + Schwerkraft (RL-Werte: 650 uu/s^2, Drag 0.0305)
	Ball.Vel *= FMath::Exp(-BallAirDrag * Dt);
	Ball.Vel.Z -= BallGravity * Dt;
	Ball.Pos += Ball.Vel * Dt;
	if (Ball.Vel.Size() > BallMaxSpeed) Ball.Vel = Ball.Vel.GetSafeNormal() * BallMaxSpeed;
	if (Ball.AngVel.Size() > BallMaxAngSpeed) Ball.AngVel = Ball.AngVel.GetSafeNormal() * BallMaxAngSpeed;
	bool bOnGround = false;
	// Boden
	if (Ball.Pos.Z < BallRadius)
	{
		Ball.Pos.Z = BallRadius;
		bOnGround = true;
		if (Ball.Vel.Z < 0.f)
		{
			Ball.Vel.Z = -Ball.Vel.Z * BallRestitution;
			if (FMath::Abs(Ball.Vel.Z) < 35.f) Ball.Vel.Z = 0.f;
		}
	}
	if (Ball.Pos.Z > FieldHeight - BallRadius) { Ball.Pos.Z = FieldHeight - BallRadius; if (Ball.Vel.Z > 0) Ball.Vel.Z *= -BallRestitution; }
	// Seitenwaende
	if (Ball.Pos.Y > FieldHalfWidth - BallRadius) { Ball.Pos.Y = FieldHalfWidth - BallRadius; if (Ball.Vel.Y > 0) Ball.Vel.Y *= -BallRestitution; }
	if (Ball.Pos.Y < -(FieldHalfWidth - BallRadius)) { Ball.Pos.Y = -(FieldHalfWidth - BallRadius); if (Ball.Vel.Y < 0) Ball.Vel.Y *= -BallRestitution; }
	// Stirnwaende mit Toroeffnung
	bool InOpening = FMath::Abs(Ball.Pos.Y) < GoalHalfWidth && Ball.Pos.Z < GoalHeight;
	if (Ball.Pos.X > FieldHalfLength - BallRadius && !InOpening)
	{
		Ball.Pos.X = FieldHalfLength - BallRadius;
		if (Ball.Vel.X > 0) Ball.Vel.X *= -BallRestitution;
	}
	if (Ball.Pos.X < -(FieldHalfLength - BallRadius) && !InOpening)
	{
		Ball.Pos.X = -(FieldHalfLength - BallRadius);
		if (Ball.Vel.X < 0) Ball.Vel.X *= -BallRestitution;
	}
	// Torraum-Rueckwand und Seiten
	if (Ball.Pos.X > FieldHalfLength + GoalDepth - BallRadius && InOpening)
	{
		Ball.Pos.X = FieldHalfLength + GoalDepth - BallRadius;
		if (Ball.Vel.X > 0) Ball.Vel.X *= -BallRestitution;
	}
	if (Ball.Pos.X < -(FieldHalfLength + GoalDepth - BallRadius) && InOpening)
	{
		Ball.Pos.X = -(FieldHalfLength + GoalDepth - BallRadius);
		if (Ball.Vel.X < 0) Ball.Vel.X *= -BallRestitution;
	}
	if (FMath::Abs(Ball.Pos.X) > FieldHalfLength && FMath::Abs(Ball.Pos.Y) > GoalHalfWidth - BallRadius && FMath::Abs(Ball.Pos.X) < FieldHalfLength + GoalDepth)
	{
		if (Ball.Pos.Y > GoalHalfWidth - BallRadius) { Ball.Pos.Y = GoalHalfWidth - BallRadius; if (Ball.Vel.Y > 0) Ball.Vel.Y *= -BallRestitution; }
		if (Ball.Pos.Y < -(GoalHalfWidth - BallRadius)) { Ball.Pos.Y = -(GoalHalfWidth - BallRadius); if (Ball.Vel.Y < 0) Ball.Vel.Y *= -BallRestitution; }
	}
	if (FMath::Abs(Ball.Pos.X) > FieldHalfLength && Ball.Pos.Z > GoalHeight - BallRadius && FMath::Abs(Ball.Pos.X) < FieldHalfLength + GoalDepth)
	{
		Ball.Pos.Z = GoalHeight - BallRadius;
		if (Ball.Vel.Z > 0) Ball.Vel.Z *= -BallRestitution;
	}
	// 45-Grad-Ecken
	if (FMath::Abs(Ball.Pos.X) + FMath::Abs(Ball.Pos.Y) > CornerSum - BallRadius)
	{
		FVector N = FVector(FMath::Sign(Ball.Pos.X), FMath::Sign(Ball.Pos.Y), 0).GetSafeNormal();
		float Pen = FMath::Abs(Ball.Pos.X) + FMath::Abs(Ball.Pos.Y) - (CornerSum - BallRadius);
		Ball.Pos -= N * Pen * 0.7071f;
		float Vn = Ball.Vel.Dot(N);
		if (Vn > 0.f) Ball.Vel -= N * Vn * (1.f + BallRestitution);
	}
	// Rollreibung am Boden + Rollgeschwindigkeit
	if (bOnGround)
	{
		FVector HV(Ball.Vel.X, Ball.Vel.Y, 0.f);
		float HS = HV.Size();
		if (HS > 0.5f)
		{
			float NewS = FMath::Max(0.f, HS - BallRollFriction * Dt);
			float Sc = NewS / HS;
			Ball.Vel.X *= Sc; Ball.Vel.Y *= Sc;
		}
		Ball.AngVel = FVector::CrossProduct(FVector::UpVector, Ball.Vel) / FMath::Max(BallRadius, 1.f);
	}
	// P7b: Ball-Orientierung aus AngVel integrieren (Legacy).
	if (Ball.AngVel.SizeSquared() > 0.0001f)
		Ball.Rot = FQuat(Ball.AngVel.GetSafeNormal(), Ball.AngVel.Size() * Dt) * Ball.Rot;
}

void FBFSim::CarBallCollisions(TArray<FMatchEvent>& Events)
{
	// Kasten-vs-Kugel-Kollision (CarLength x CarWidth x CarHeight, yaw-orientiert)
	const float HalfL = CarLength * 0.5f;
	const float HalfW = CarWidth * 0.5f;
	const float HalfH = CarHeight * 0.5f;
	for (auto& C : Cars)
	{
		if (!C.Active || C.RespawnTimer > 0.f) continue;
		FVector Fwd(FMath::Cos(FMath::DegreesToRadians(C.YawDeg)), FMath::Sin(FMath::DegreesToRadians(C.YawDeg)), 0.f);
		FVector Right(-Fwd.Y, Fwd.X, 0.f);
		FVector Rel = Ball.Pos - C.Pos;
		FVector Local(Rel.Dot(Fwd), Rel.Dot(Right), Rel.Z);
		FVector Closest(FMath::Clamp(Local.X, -HalfL, HalfL), FMath::Clamp(Local.Y, -HalfW, HalfW), FMath::Clamp(Local.Z, -HalfH, HalfH));
		FVector Delta = Local - Closest;
		float Dist = Delta.Size();
		if (Dist >= BallRadius) continue;
		FVector LocalN;
		if (Dist > 0.001f)
		{
			LocalN = Delta / Dist;
		}
		else
		{
			float Dx = HalfL - FMath::Abs(Local.X);
			float Dy = HalfW - FMath::Abs(Local.Y);
			float Dz = HalfH - FMath::Abs(Local.Z);
			if (Dx <= Dy && Dx <= Dz) LocalN = FVector(Local.X == 0.f ? 1.f : FMath::Sign(Local.X), 0.f, 0.f);
			else if (Dy <= Dz) LocalN = FVector(0.f, Local.Y == 0.f ? 1.f : FMath::Sign(Local.Y), 0.f);
			else LocalN = FVector(0.f, 0.f, Local.Z == 0.f ? 1.f : FMath::Sign(Local.Z));
			Dist = 0.f;
		}
		FVector N = Fwd * LocalN.X + Right * LocalN.Y + FVector(0.f, 0.f, LocalN.Z);
		Ball.Pos += N * (BallRadius - Dist);
		FVector VRel = Ball.Vel - C.Vel;
		float Vn = VRel.Dot(N);
		if (Vn < 0.f)
		{
			float J = -(1.f + 0.65f) * Vn / (1.f / BallMass + 1.f / CarMass);
			Ball.Vel += N * (J / BallMass);
			C.Vel -= N * (J / CarMass) * 0.6f;
			float Bonus = 200.f;
			if (C.Boosting) Bonus += 600.f;
			if (C.Supersonic) Bonus += 600.f;
			Ball.Vel += N * Bonus;
			LastTouchSlot = C.Slot; LastTouchTeam = C.Team;
			Events.Add(MakeEvent(TEXT("hit"), C.Slot, -1, -1, -1, J, FString(), false, Ball.Pos));
			if (C.ShotCooldown <= 0.f && C.Speed() > 600.f)
			{
				bool Toward = (C.Team == 0 && Ball.Vel.X > 1200.f) || (C.Team == 1 && Ball.Vel.X < -1200.f);
				if (Toward) { C.Shots++; C.ShotCooldown = 0.6f; }
			}
		}
	}
}

void FBFSim::CarCarCollisions(TArray<FMatchEvent>& Events)
{
	const float MinDist = 170.f;
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		if (!Cars[i].Active || Cars[i].RespawnTimer > 0.f) continue;
		for (int32 j = i + 1; j < Cars.Num(); ++j)
		{
			if (!Cars[j].Active || Cars[j].RespawnTimer > 0.f) continue;
			FVector D = Cars[j].Pos - Cars[i].Pos;
			float Dist = D.Size();
			if (Dist >= MinDist || Dist < 0.01f) continue;
			FVector N = D / Dist;
			float Pen = MinDist - Dist;
			Cars[i].Pos -= N * Pen * 0.5f;
			Cars[j].Pos += N * Pen * 0.5f;
			float Approach = (Cars[i].Vel - Cars[j].Vel).Dot(N);
			if (bDemolitionEnabled && Cars[i].Team != Cars[j].Team)
			{
				if (Cars[i].Supersonic && Approach > DemolitionMinApproach)
				{
					Cars[j].RespawnTimer = RespawnTime; Cars[j].Active = false; Cars[j].Vel = FVector::ZeroVector;
					Events.Add(MakeEvent(TEXT("demolition"), -1, i, j, -1, 0.f, FString(), false, Cars[j].Pos));
					continue;
				}
				if (Cars[j].Supersonic && -Approach > DemolitionMinApproach)
				{
					Cars[i].RespawnTimer = RespawnTime; Cars[i].Active = false; Cars[i].Vel = FVector::ZeroVector;
					Events.Add(MakeEvent(TEXT("demolition"), -1, j, i, -1, 0.f, FString(), false, Cars[i].Pos));
					continue;
				}
			}
			if (Approach > 0.f)
			{
				float Imp = 1.3f * Approach * 0.5f;
				Cars[i].Vel -= N * Imp;
				Cars[j].Vel += N * Imp;
			}
		}
	}
}

void FBFSim::StepPads(float Dt, TArray<FMatchEvent>& Events)
{
	for (auto& P : Pads)
	{
		if (!P.Active)
		{
			P.Timer -= Dt;
			if (P.Timer <= 0.f) { P.Timer = 0.f; P.Active = true; }
		}
	}
	for (auto& P : Pads)
	{
		if (!P.Active) continue;
		float Radius = P.Big ? PadBigRadius : PadSmallRadius;
		float Height = P.Big ? PadBigHeight : PadSmallHeight;
		for (auto& C : Cars)
		{
			if (!C.Active || C.RespawnTimer > 0.f) continue;
			if (C.Pos.Z > Height + 120.f) continue; // Fahrzeug muss nahe der Pad-Fläche sein
			if (C.Boost >= BoostMax) continue;
			FVector D(C.Pos.X - P.Pos.X, C.Pos.Y - P.Pos.Y, 0);
			if (D.SizeSquared() <= Radius * Radius)
			{
				C.Boost = FMath::Min(BoostMax, C.Boost + (P.Big ? PadBigAmount : PadSmallAmount));
				P.Active = false;
				P.Timer = P.Big ? PadBigRespawn : PadSmallRespawn;
				Events.Add(MakeEvent(TEXT("pickup"), C.Slot, -1, -1, -1, 0.f, FString(), false, P.Pos));
				break;
			}
		}
	}
}

void FBFSim::StepRespawns(float Dt, TArray<FMatchEvent>& Events)
{
	for (auto& C : Cars)
	{
		if (C.RespawnTimer > 0.f)
		{
			C.RespawnTimer = FMath::Max(0.f, C.RespawnTimer - Dt);
			if (C.RespawnTimer <= 0.f)
			{
				RespawnCar(C);
				Events.Add(MakeEvent(TEXT("respawn"), C.Slot, -1, -1, -1, 0.f, FString(), false, C.Pos));
			}
		}
	}
}

void FBFSim::RespawnCar(FSimCar& C)
{
	C.Pos = FVector(C.Team == 0 ? -3000.f * ArenaHorizontalScale : 3000.f * ArenaHorizontalScale, 0.f, CarRestOffset); // P11-6: -3450/+3450
	C.Vel = FVector::ZeroVector;
	C.YawDeg = C.Team == 0 ? 0.f : 180.f;
	C.Boost = BoostStart; C.Boosting = false; C.Supersonic = false;
	C.Active = true; C.RespawnTimer = 0; C.Grounded = true; C.CanDoubleJump = true;
	C.PitchVis = 0; C.RollVis = 0; C.PrevJump = false; C.FlipTimer = 0;
	C.AngVel = FVector::ZeroVector; C.SyncRotFromLegacy();
	if (bUseRocketSim) PushCarStateToPhysics(C);
}

void FBFSim::CheckGoal(TArray<FMatchEvent>& Events)
{
	if (GoalScored) return;
	int32 ScoringTeam = -1;
	if (Ball.Pos.X - BallRadius > FieldHalfLength && FMath::Abs(Ball.Pos.Y) < GoalHalfWidth && Ball.Pos.Z < GoalHeight) ScoringTeam = 0; // Blau schiesst ins +X-Tor
	else if (Ball.Pos.X + BallRadius < -FieldHalfLength && FMath::Abs(Ball.Pos.Y) < GoalHalfWidth && Ball.Pos.Z < GoalHeight) ScoringTeam = 1;
	if (ScoringTeam < 0) return;
	GoalScored = true;
	Score[ScoringTeam]++;
	bool OwnGoal = false;
	if (LastTouchSlot >= 0 && LastTouchSlot < Cars.Num())
	{
		if (Cars[LastTouchSlot].Team == ScoringTeam) Cars[LastTouchSlot].Goals++;
		else { OwnGoal = true; Cars[LastTouchSlot].OwnGoals++; }
	}
	LastGoalTeam = ScoringTeam; LastGoalOwnGoal = OwnGoal;
	LastGoalName = (LastTouchSlot >= 0 && LastTouchSlot < Names.Num() && !Names[LastTouchSlot].IsEmpty()) ? Names[LastTouchSlot] : TEXT("Unbekannt");
	if (LastTouchSlot >= 0 && LastTouchSlot < Cars.Num()) Events.Add(MakeEvent(TEXT("goal"), LastTouchSlot, -1, -1, ScoringTeam, 0.f, LastGoalName, OwnGoal, Ball.Pos));
	else Events.Add(MakeEvent(TEXT("goal"), -1, -1, -1, ScoringTeam, 0.f, LastGoalName, OwnGoal, Ball.Pos));
	State = EBFMatchState::GoalPause;
	GoalPause = GoalPauseTime;
	GoalPendingEnd = Overtime || TimeExpired || TimeLeft <= 0.f;
}

void FBFSim::CheckTrainingGoal(TArray<FMatchEvent>& Events)
{
	if (TrainingShotDone) return;
	if (Ball.Pos.X - BallRadius > FieldHalfLength && FMath::Abs(Ball.Pos.Y) < GoalHalfWidth && Ball.Pos.Z < GoalHeight)
	{
		if (TrainingMode != 0 && TrainingShotDone) return;
		TrainingShotDone = true; TrainingGoals++;
		if (TrainingMode != 0)
		{
			TrainingAttempts++; TrainingStreak++; TrainingBestStreak = FMath::Max(TrainingBestStreak, TrainingStreak);
		}
		Events.Add(MakeEvent(TEXT("goal"), 0, -1, -1, 0, 0.f, TEXT("Tor!"), false, Ball.Pos));
		TrainingBallTimer = 1.1f;
	}
	else if (Ball.Pos.X + BallRadius < -FieldHalfLength && FMath::Abs(Ball.Pos.Y) < GoalHalfWidth && Ball.Pos.Z < GoalHeight)
	{
		if (TrainingMode != 0 && TrainingShotDone) return;
		TrainingShotDone = true;
		if (TrainingMode != 0) { TrainingAttempts++; TrainingStreak = 0; }
		Events.Add(MakeEvent(TEXT("miss"), 0));
		TrainingBallTimer = 0.7f;
	}
}

void FBFSim::SpawnTrainingBallPublic() { SpawnTrainingBall(); }

void FBFSim::SpawnTrainingBall()
{
	(void)FMath::FRandRange(0.f, 1.f); // Zufall wird ueber FRandRange bereitgestellt
	// P11-6: horizontale Spawnranges mit ArenaHorizontalScale skaliert, Z unveraendert.
	if (TrainingMode == 1)
	{
		Ball.Pos = FVector(FMath::RandRange(600.f * ArenaHorizontalScale, 3600.f * ArenaHorizontalScale), FMath::RandRange(-1800.f * ArenaHorizontalScale, 1800.f * ArenaHorizontalScale), BallRadius);
	}
	else
	{
		Ball.Pos = FVector(FMath::RandRange(800.f * ArenaHorizontalScale, 3400.f * ArenaHorizontalScale), FMath::RandRange(-1300.f * ArenaHorizontalScale, 1300.f * ArenaHorizontalScale), FMath::RandRange(600.f, 1050.f));
	}
	Ball.Vel = FVector::ZeroVector;
	Ball.AngVel = FVector::ZeroVector;
	TrainingShotDone = false; TrainingShotTimer = 0.f; TrainingBallTimer = 0.f;
	if (bUseRocketSim) PushBallStateToPhysics();
}

void FBFSim::FinishRegular(TArray<FMatchEvent>& Events)
{
	TimeExpired = false;
	if (Score[0] == Score[1])
	{
		Overtime = true;
		ResetKickoff();
		State = EBFMatchState::Countdown;
		Countdown = CountdownTime;
		Events.Add(MakeEvent(TEXT("overtime")));
	}
	else EndByScore(Events);
}

void FBFSim::EndByScore(TArray<FMatchEvent>& Events)
{
	Winner = Score[0] > Score[1] ? 0 : 1;
	State = EBFMatchState::Ended;
	Events.Add(MakeEvent(TEXT("end"), -1, -1, -1, Winner));
}
