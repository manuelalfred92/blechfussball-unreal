#include "BFBot.h"
#include "BFConfig.h"

void BFBotAI::Setup(int32 InSlot, int32 InTeam, int32 InDifficulty)
{
	Slot = InSlot; Team = InTeam; Difficulty = FMath::Clamp(InDifficulty, 0, 2);
	DecideTimer = 0.f; Target = FVector::ZeroVector; JumpCd = 0.f; BoostHold = 0.f;
}

FBFInput BFBotAI::Think(float Dt, const FBFSim& Sim, const FSimCar& Car)
{
	FBFInput In;
	if (!Car.Active || Car.RespawnTimer > 0.f) return In;
	JumpCd = FMath::Max(0.f, JumpCd - Dt);
	BoostHold = FMath::Max(0.f, BoostHold - Dt);
	DecideTimer -= Dt;
	if (DecideTimer <= 0.f)
	{
		DecideTimer = (Difficulty == 0 ? 0.35f : Difficulty == 1 ? 0.2f : 0.1f);
		// Angreifer = naechster Teamkollege am Ball
		int32 Nearest = -1; float Best = 1e18f;
		for (const auto& C : Sim.Cars)
		{
			if (C.Team != Team || !C.Active || C.RespawnTimer > 0.f) continue;
			float D = FVector::DistSquared(C.Pos, Sim.Ball.Pos);
			if (D < Best) { Best = D; Nearest = C.Slot; }
		}
		float AttackSign = Team == 0 ? 1.f : -1.f;
		FVector AttackGoal(AttackSign * BFConfig::FieldHalfLength, 0, 0);
		FVector OwnGoal(-AttackSign * BFConfig::FieldHalfLength, 0, 0);
		float Noise = Difficulty == 0 ? 160.f : Difficulty == 1 ? 70.f : 25.f;
		if (Nearest == Slot)
		{
			FVector ToGoal = AttackGoal - Sim.Ball.Pos; ToGoal.Z = 0;
			FVector Dir = ToGoal.SizeSquared() > 1.f ? ToGoal.GetSafeNormal() : FVector(AttackSign, 0, 0);
			FVector Behind = Sim.Ball.Pos - Dir * 240.f; Behind.Z = 0;
			bool OnGoalSide = FVector::DotProduct(Car.Pos - Sim.Ball.Pos, Dir) > 0.f;
			Target = (OnGoalSide && FVector::Dist(Car.Pos, Behind) > 350.f) ? Behind : FVector(Sim.Ball.Pos.X, Sim.Ball.Pos.Y, 0);
		}
		else
		{
			FVector Away = Sim.Ball.Pos - OwnGoal; Away.Z = 0;
			if (FVector2D(Sim.Ball.Pos.X - OwnGoal.X, Sim.Ball.Pos.Y - OwnGoal.Y).Size() < 3000.f)
				Target = Sim.Ball.Pos - Away.GetSafeNormal() * 240.f;
			else
			{
				FVector2D SafeDir = FVector2D(Sim.Ball.Pos.X - OwnGoal.X, Sim.Ball.Pos.Y - OwnGoal.Y).GetSafeNormal();
				Target = OwnGoal + FVector(SafeDir.X, SafeDir.Y, 0) * 900.f;
			}
			Target.Z = 0;
		}
		Target.X += FMath::RandRange(-Noise, Noise);
		Target.Y += FMath::RandRange(-Noise, Noise);
	}
	FVector ToTarget = Target - Car.Pos; ToTarget.Z = 0;
	float Dist = ToTarget.Size();
	float DesiredYaw = Dist > 1.f ? FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X)) : Car.YawDeg;
	float AngErr = FMath::Fmod(DesiredYaw - Car.YawDeg + 540.f, 360.f) - 180.f;
	if (AngErr < -180.f) AngErr += 360.f;
	In.Steer = FMath::Clamp(AngErr * 0.04f, -1.f, 1.f);
	In.Throttle = Difficulty == 0 ? 0.75f : Difficulty == 1 ? 0.9f : 1.0f;
	if (FMath::Abs(AngErr) > 126.f && Car.Speed() < 600.f) { In.Throttle = -1.f; In.Steer = -In.Steer; }
	if (Car.Boost > 5.f && FMath::Abs(AngErr) < 15.f && Dist > 600.f && (BoostHold > 0.f || FMath::FRand() < (Difficulty == 0 ? 0.3f : Difficulty == 1 ? 0.7f : 1.f)))
	{
		In.Boost = true; BoostHold = 0.25f;
	}
	FVector Bd = Sim.Ball.Pos - Car.Pos;
	float BDist = FVector2D(Bd.X, Bd.Y).Size();
	if (JumpCd <= 0.f && Car.Grounded && BDist < 280.f && Bd.Z > 160.f && Bd.Z < 650.f) { In.Jump = true; JumpCd = Difficulty == 0 ? 0.9f : Difficulty == 1 ? 0.6f : 0.4f; }
	else if (JumpCd <= 0.f && !Car.Grounded && Car.CanDoubleJump && BDist < 240.f && Bd.Z > 200.f) { In.Jump = true; JumpCd = Difficulty == 0 ? 0.9f : Difficulty == 1 ? 0.6f : 0.4f; }
	if (Difficulty == 0 && FMath::FRand() < 0.03f) In.Steer = FMath::Clamp(In.Steer + FMath::RandRange(-0.5f, 0.5f), -1.f, 1.f);
	// Flugsteuerung spiegeln (P4): Pitch=Throttle, Yaw=Steer, Roll=AirRoll.
	// AirRoll wird vom Bot nicht gesetzt (0), also Roll=0.
	In.Pitch = In.Throttle;
	In.Yaw = In.Steer;
	In.Roll = In.AirRoll;
	return In;
}
