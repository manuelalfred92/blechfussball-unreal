// P12-3/P12-5/P12m - Messung nur (keine Physik-Aenderung): zentrale /
// aussermittige / Dach-Kanten-Treffer und Dach-Balancing mit der Hitbox
// des aktiven Profils (rl_nah = Octane-Hitbox Modus 0 seit P12m;
// Ballmasse 1.0, Gravity 1.0, BallHitScale 1.0 ausser ausdruecklicher
// Varianten-Messung in 5). Wachen (c) pruefen, dass rl_nah die Octane-Box
// ist, und (d), dass die formnahe Huelle (Modus 2) davon abweicht.
// Koordinaten sind RS-Koordinaten: Auto faehrt in +RS.X (RS.x =
// Vorwaertsachse), RS.z = hoch. Arena ist 15 % groesser aktiv.
// Harte Asserts nur fuer Messgueltigkeit (Kontakt gefunden, Werte
// endlich/plausibel) sowie die zwei Referenzwachen (a) und (b) im Test.
// Alle anderen Werte werden per AddInfo protokolliert.
#include "../BFArenaGeometry.h"
#include "../BFConfig.h"
#include "../BFDebug.h"
#include "../BFProfile.h"
#include "BFRocketSim.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

namespace
{
	constexpr float RoofTopRelZ = BFConfig::OctaneHitboxMaxZ; // 40.085
	constexpr float HitboxOffsetX = BFConfig::OctaneHitboxOffsetX; // 13.876
	constexpr float HalfLength = BFConfig::OctaneHitboxLength * 0.5f; // 60.2535
	constexpr float HalfWidth = BFConfig::OctaneHitboxWidth * 0.5f;   // 43.3495
	constexpr float BallRadius = BFConfig::BallRadius;                // 91.25

	bool IsFiniteF(float V) { return V == V && V > -3.4e38f && V < 3.4e38f; }
	bool IsFiniteVec(const FVector& V) { return IsFiniteF(V.X) && IsFiniteF(V.Y) && IsFiniteF(V.Z); }

	float ElevationDeg(const FVector& V)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(V.Z, FMath::Sqrt(V.X * V.X + V.Y * V.Y)));
	}
	float LateralDeg(const FVector& V)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X));
	}

	// P12m: Modus = Hitbox des aktiven Profils (Standard rl_nah = 0 Octane).
	// Feste 0 war der Fehler: seit P12e galt rl_nah mit Modus 2 als
	// "Octane-Referenz", obwohl die Huelle andere Kontaktwinkel liefert.
	int32 MakeArenaFor(float BallHitScale, int32 HitboxMode, FString& OutError)
	{
		BFRS::SetBallMassScale(1.0f);
		BFRS::SetGravityScale(1.0f);
		BFRS::SetBallHitScale(BallHitScale);
		BFRS::SetHitboxMode(HitboxMode);
		return BFRS::CreateArena(120.f, &OutError);
	}

	int32 MakeArena(float BallHitScale, FString& OutError)
	{
		return MakeArenaFor(BallHitScale, GetBFPhysicsProfileData().HitboxMode, OutError);
	}

	struct FHitMeasurement
	{
		bool bArenaOk = false;
		bool bContact = false;
		int32 ContactTick = -1; // 120-Hz-Tick ab Start
		FVector CarVelPre = FVector::ZeroVector;
		FVector CarVelPost = FVector::ZeroVector;
		FVector BallVelAtContact = FVector::ZeroVector;
		FVector BallVelAtPlus6 = FVector::ZeroVector;
		FVector BallPosAtContact = FVector::ZeroVector;
		FVector BallPosAtPlus120 = FVector::ZeroVector;
		float CarAngVelPost = 0.f;
		float MaxHeight3s = -1.f; // max. Ball-Z vom Kontakt bis +360 Ticks (3 s)
		FVector FinalCarPos = FVector::ZeroVector; // nur ohne Kontakt
		FVector FinalCarVel = FVector::ZeroVector;
	};

	FHitMeasurement RunHit(const FVector& CarStart, const FVector& CarVel, float Throttle, const FVector& BallStart,
		int32 HitboxMode = -1)
	{
		FHitMeasurement R;
		FString Err;
		const int32 Arena = HitboxMode < 0 ? MakeArena(1.0f, Err) : MakeArenaFor(1.0f, HitboxMode, Err);
		if (Arena < 0) return R;
		R.bArenaOk = true;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0 || !BFRS::SetCarState(Arena, Car, CarStart, FQuat::Identity, CarVel, FVector::ZeroVector, 33.f)
			|| !BFRS::SetBallState(Arena, BallStart, FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		BFRS::SetCarInput(Arena, Car, Throttle, 0.f, 0.f, 0.f, 0.f, false, false, false);

		BFRS::FBFRSMappedCar PrevCar;
		BFRS::FBFRSBall PrevBall;
		if (!BFRS::GetCarState(Arena, Car, PrevCar) || !BFRS::GetBallState(Arena, PrevBall))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}

		BFRS::FBFRSMappedCar LastCar;
		for (int32 Tick = 1; Tick <= 720; ++Tick)
		{
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar CarState;
			BFRS::FBFRSBall BallState;
			if (!BFRS::GetCarState(Arena, Car, CarState) || !BFRS::GetBallState(Arena, BallState)) break;
			LastCar = CarState;
			// Horizontale Geschwindigkeit: bei Dach-Kanten-Treffern (Ball
			// faellt ab 140/160) wuerde die Gesamtgeschwindigkeit schon
			// durch den freien Fall > 50 uu/s feuern, bevor das Auto kommt.
			const float HorizSpeed = FMath::Sqrt(BallState.Velocity.X * BallState.Velocity.X + BallState.Velocity.Y * BallState.Velocity.Y);
			if (!R.bContact && HorizSpeed > 50.f)
			{
				R.bContact = true;
				R.ContactTick = Tick;
				R.CarVelPre = PrevCar.Velocity;
				R.CarVelPost = CarState.Velocity;
				R.BallVelAtContact = BallState.Velocity;
				R.BallPosAtContact = BallState.Position;
				R.CarAngVelPost = CarState.AngularVelocity.Size();
				R.MaxHeight3s = BallState.Position.Z;
				// Bis +360 Ticks (3 s) weiter: +6 Ticks, +120 Ticks (1 s), Max-Hoehe.
				for (int32 Post = 1; Post <= 360; ++Post)
				{
					BFRS::Step(Arena, 1);
					BFRS::FBFRSBall PostBall;
					if (!BFRS::GetBallState(Arena, PostBall)) break;
					R.MaxHeight3s = FMath::Max(R.MaxHeight3s, PostBall.Position.Z);
					if (Post == 6) R.BallVelAtPlus6 = PostBall.Velocity;
					if (Post == 120) R.BallPosAtPlus120 = PostBall.Position;
				}
				break;
			}
			PrevCar = CarState;
			PrevBall = BallState;
		}
		if (!R.bContact)
		{
			R.FinalCarPos = LastCar.Position;
			R.FinalCarVel = LastCar.Velocity;
		}
		BFRS::DestroyArena(Arena);
		return R;
	}

	struct FRoofRun
	{
		bool bSetupOk = false;
		bool bCarSettled = false;
		float CarRestZ = 0.f;
		int32 RollOffTick = -1; // erster Tick ohne Dach-Kontakt (Halblaenge / Gap), -1 = nie
		float RollOffTimeSec = -1.f;
		float SpeedAtLeave = 0.f;
		float FinalRelX = 0.f, FinalRelY = 0.f, FinalGap = 0.f; // Gap = Ball-Z - (Auto-Z + Dach) - BallRadius
		float MaxAbsRelX = 0.f, MaxAbsRelY = 0.f;
		float FinalBallSpeed = 0.f;
		float FinalCarAngVel = 0.f;
		bool bOnRoofAtEnd = false;
		bool bStayedWithinLimits = true; // alle Ticks: |relX|<80, |relY|<60 und Kontakt-Gap
		int32 NumOnRoofTicks = 0;
	};

	// Ball mittig auf das Dach setzen (Auto 60 Ticks aufgesetzt, Ruhe-Zustand
	// gelesen), dann DurationTicks schrittweise (120 Hz). CtrlSign: +1 =
	// Nachlauf-Regler (+k*relX + d*relVx), -1 = wörtlich vorgeschlagene
	// Form (-k*relX - d*relVx). Steer-Regler nur bei bUseSteerCtrl.
	FRoofRun RunRoof(bool bUseThrottleCtrl, int32 CtrlSign, bool bUseSteerCtrl, int32 SteerSign, float InitialBallVelY, int32 DurationTicks)
	{
		FRoofRun R;
		FString Err;
		const int32 Arena = MakeArena(1.0f, Err);
		if (Arena < 0) return R;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0 || !BFRS::SetCarState(Arena, Car, FVector(-1500.f, 0.f, 17.03f), FQuat::Identity,
			FVector::ZeroVector, FVector::ZeroVector, 33.f))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 60);
		BFRS::FBFRSMappedCar Rest;
		if (!BFRS::GetCarState(Arena, Car, Rest))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.CarRestZ = Rest.Position.Z;
		R.bCarSettled = (Rest.Position.Z > 16.f && Rest.Position.Z < 18.5f && Rest.Velocity.Size() < 10.f);
		// Ball mittig auf Dach: Auto-Pos + (13.876, 0, 40.085 + 91.25).
		// SetBallState weckt bei Vel 0 mit -1 uu/s in Z (Wake-Mechanik).
		const FVector BallPos(Rest.Position.X + HitboxOffsetX, Rest.Position.Y, Rest.Position.Z + RoofTopRelZ + BallRadius);
		if (!BFRS::SetBallState(Arena, BallPos, FQuat::Identity, FVector(0.f, InitialBallVelY, 0.f), FVector::ZeroVector))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.bSetupOk = true;

		for (int32 Tick = 1; Tick <= DurationTicks; ++Tick)
		{
			BFRS::FBFRSMappedCar CarState;
			BFRS::FBFRSBall BallState;
			if (!BFRS::GetCarState(Arena, Car, CarState) || !BFRS::GetBallState(Arena, BallState)) break;
			const float RelX = BallState.Position.X - (CarState.Position.X + HitboxOffsetX);
			const float RelY = BallState.Position.Y - CarState.Position.Y;
			const float RelVx = BallState.Velocity.X - CarState.Velocity.X;
			const float RelVy = BallState.Velocity.Y - CarState.Velocity.Y;
			float Throttle = 0.f, Steer = 0.f;
			if (bUseThrottleCtrl)
				Throttle = FMath::Clamp(static_cast<float>(CtrlSign) * (0.05f * RelX + 0.02f * RelVx), -1.f, 1.f);
			if (bUseSteerCtrl)
				Steer = FMath::Clamp(static_cast<float>(SteerSign) * (0.05f * RelY + 0.02f * RelVy), -1.f, 1.f);
			BFRS::SetCarInput(Arena, Car, Throttle, Steer, 0.f, 0.f, 0.f, false, false, false);
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar PostCar;
			BFRS::FBFRSBall PostBall;
			if (!BFRS::GetCarState(Arena, Car, PostCar) || !BFRS::GetBallState(Arena, PostBall)) break;
			const float PRelX = PostBall.Position.X - (PostCar.Position.X + HitboxOffsetX);
			const float PRelY = PostBall.Position.Y - PostCar.Position.Y;
			const float PGap = PostBall.Position.Z - (PostCar.Position.Z + RoofTopRelZ) - BallRadius;
			R.MaxAbsRelX = FMath::Max(R.MaxAbsRelX, FMath::Abs(PRelX));
			R.MaxAbsRelY = FMath::Max(R.MaxAbsRelY, FMath::Abs(PRelY));
			const bool bOnRoof = FMath::Abs(PRelX) <= HalfLength && FMath::Abs(PRelY) <= HalfWidth
				&& PGap >= -15.f && PGap <= 15.f;
			if (bOnRoof) ++R.NumOnRoofTicks;
			if (!(FMath::Abs(PRelX) < 80.f && FMath::Abs(PRelY) < 60.f && PGap >= -15.f && PGap <= 15.f))
				R.bStayedWithinLimits = false;
			if (R.RollOffTick < 0 && !bOnRoof)
			{
				R.RollOffTick = Tick;
				R.RollOffTimeSec = static_cast<float>(Tick) / 120.f;
				R.SpeedAtLeave = PostBall.Velocity.Size();
			}
			R.FinalRelX = PRelX; R.FinalRelY = PRelY; R.FinalGap = PGap;
			R.FinalBallSpeed = PostBall.Velocity.Size();
			R.FinalCarAngVel = PostCar.AngularVelocity.Size();
			R.bOnRoofAtEnd = bOnRoof;
		}
		BFRS::DestroyArena(Arena);
		return R;
	}

	struct FDropRun
	{
		bool bSetupOk = false;
		bool bContact = false;
		int32 ContactTick = -1;
		FVector BallVelPre = FVector::ZeroVector;
		FVector BallVelPost = FVector::ZeroVector;
		FVector BallVelPlus6 = FVector::ZeroVector;
		FVector BallDelta = FVector::ZeroVector;
		float CarAngVelPost = 0.f;
		float BallAngVelPost = 0.f;
		float MinGap = 1e9f;
		FVector FinalBallPos = FVector::ZeroVector;
		FVector FinalBallVel = FVector::ZeroVector;
		float FinalGap = 0.f;
		float FinalRelX = 0.f, FinalRelY = 0.f;
	};

	FDropRun RunDrop(float BallHitScale)
	{
		FDropRun R;
		FString Err;
		const int32 Arena = MakeArena(BallHitScale, Err);
		if (Arena < 0) return R;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0 || !BFRS::SetCarState(Arena, Car, FVector(-1500.f, 0.f, 17.03f), FQuat::Identity,
			FVector::ZeroVector, FVector::ZeroVector, 33.f))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 60);
		BFRS::FBFRSMappedCar Rest;
		if (!BFRS::GetCarState(Arena, Car, Rest))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		// Ball 2 uu ueber dem Dach, Vel (0,0,-10).
		const FVector BallPos(Rest.Position.X + HitboxOffsetX, Rest.Position.Y, Rest.Position.Z + RoofTopRelZ + BallRadius + 2.f);
		if (!BFRS::SetBallState(Arena, BallPos, FQuat::Identity, FVector(0.f, 0.f, -10.f), FVector::ZeroVector))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.bSetupOk = true;
		BFRS::FBFRSBall PrevBall;
		if (!BFRS::GetBallState(Arena, PrevBall))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		for (int32 Tick = 1; Tick <= 240; ++Tick)
		{
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar CarState;
			BFRS::FBFRSBall BallState;
			if (!BFRS::GetCarState(Arena, Car, CarState) || !BFRS::GetBallState(Arena, BallState)) break;
			const float Gap = BallState.Position.Z - (CarState.Position.Z + RoofTopRelZ) - BallRadius;
			const float RelX = BallState.Position.X - (CarState.Position.X + HitboxOffsetX);
			const float RelY = BallState.Position.Y - CarState.Position.Y;
			R.MinGap = FMath::Min(R.MinGap, Gap);
			R.FinalBallPos = BallState.Position;
			R.FinalBallVel = BallState.Velocity;
			R.FinalGap = Gap;
			R.FinalRelX = RelX; R.FinalRelY = RelY;
			// Nur der erste Dach-Treffer: Z-Geschwindigkeit kehrt von
			// fallend nach aufsteigend um, Ball ueber dem Dach-Fussabdruck
			// und Gap <= 2. Gap-Schwellen feuern nie bzw. zu spaet:
			// Bullet loest den Kontakt im selben Tick auf, der Ball
			// ruht danach mit Gap ~1.0 auf dem Dach und gewinnt bei
			// jedem Kontakt X-Geschwindigkeit (gemessen: 113 uu/s bei
			// Tick 170). BallVelPre ist die Vor-Tick-Geschwindigkeit.
			if (!R.bContact && Gap >= -15.f && Gap <= 2.0f
				&& FMath::Abs(RelX) <= HalfLength && FMath::Abs(RelY) <= HalfWidth
				&& PrevBall.Velocity.Z < -5.f && BallState.Velocity.Z > PrevBall.Velocity.Z + 2.f)
			{
				R.bContact = true;
				R.ContactTick = Tick;
				R.BallVelPre = PrevBall.Velocity;
				R.BallVelPost = BallState.Velocity;
				R.BallDelta = BallState.Velocity - PrevBall.Velocity;
				R.CarAngVelPost = CarState.AngularVelocity.Size();
				R.BallAngVelPost = BallState.AngularVelocity.Size();
				for (int32 Post = 1; Post <= 6; ++Post)
				{
					BFRS::Step(Arena, 1);
					BFRS::FBFRSBall PostBall;
					if (BFRS::GetBallState(Arena, PostBall) && Post == 6) R.BallVelPlus6 = PostBall.Velocity;
				}
				break;
			}
			PrevBall = BallState;
		}
		BFRS::DestroyArena(Arena);
		return R;
	}

	float YawDeg(const FQuat& Q) { return FRotator(Q).Yaw; }

	float WrapDeg(float Deg)
	{
		while (Deg > 180.f) Deg -= 360.f;
		while (Deg <= -180.f) Deg += 360.f;
		return Deg;
	}

	// Steer-Vorzeichen in der Roh-BFRS-Arena: Auto aufrecht aufgesetzt,
	// Throttle 0.3 + Steer +0.2 fuer 0.5 s (60 Ticks). TurnSign = +1,
	// wenn Steer +0.2 das Auto Richtung +RS.y dreht (DeltaY/Yaw > 0).
	// Regler-Multiplikator: steer = TurnSign * clamp(ky*(-relY) + dy*(-relVy)).
	struct FSteerProbe
	{
		bool bOk = false;
		int32 TurnSign = 0; // +1 / -1 / 0 = unklar
		float DeltaY = 0.f;
		float DeltaYawDeg = 0.f;
		float StartY = 0.f;
		float EndY = 0.f;
		float StartYawDeg = 0.f;
		float EndYawDeg = 0.f;
		float StartX = 0.f;
		float EndX = 0.f;
	};

	FSteerProbe MeasureSteerSign()
	{
		FSteerProbe P;
		FString Err;
		const int32 Arena = MakeArena(1.0f, Err);
		if (Arena < 0) return P;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0 || !BFRS::SetCarState(Arena, Car, FVector(-1500.f, 0.f, 17.03f), FQuat::Identity,
			FVector::ZeroVector, FVector::ZeroVector, 33.f))
		{
			BFRS::DestroyArena(Arena);
			return P;
		}
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 60);
		BFRS::FBFRSMappedCar Start;
		if (!BFRS::GetCarState(Arena, Car, Start))
		{
			BFRS::DestroyArena(Arena);
			return P;
		}
		P.StartX = Start.Position.X; P.StartY = Start.Position.Y;
		P.StartYawDeg = YawDeg(Start.Rotation);
		BFRS::SetCarInput(Arena, Car, 0.3f, 0.2f, 0.f, 0.f, 0.f, false, false, false);
		for (int32 Tick = 0; Tick < 60; ++Tick) BFRS::Step(Arena, 1);
		BFRS::FBFRSMappedCar End;
		if (!BFRS::GetCarState(Arena, Car, End))
		{
			BFRS::DestroyArena(Arena);
			return P;
		}
		P.EndX = End.Position.X; P.EndY = End.Position.Y;
		P.EndYawDeg = YawDeg(End.Rotation);
		P.DeltaY = P.EndY - P.StartY;
		P.DeltaYawDeg = WrapDeg(P.EndYawDeg - P.StartYawDeg);
		P.bOk = IsFiniteF(P.DeltaY) && IsFiniteF(P.DeltaYawDeg);
		if (FMath::Abs(P.DeltaY) >= 1.0f) P.TurnSign = P.DeltaY > 0.f ? 1 : -1;
		else if (FMath::Abs(P.DeltaYawDeg) >= 0.5f) P.TurnSign = P.DeltaYawDeg > 0.f ? 1 : -1;
		else if (FMath::Abs(P.DeltaY) > 0.1f) P.TurnSign = P.DeltaY > 0.f ? 1 : -1;
		BFRS::DestroyArena(Arena);
		return P;
	}

	struct FGains { float Kx; float Dx; float Ky; float Dy; float DeadbandY = 0.f; };

	struct FRoof2Run
	{
		bool bSetupOk = false;
		bool bCarSettled = false;
		float CarRestZ = 0.f;
		int32 RollOffTick = -1; // erster Tick ausserhalb |relX|<=60, |relY|<=43 und Gap [-15,15]
		float SurvivedSec = 0.f; // 10.0, wenn RollOffTick < 0
		bool bHeld = false;      // alle 1200 Ticks innerhalb der Dachflaeche
		float MaxAbsRelX = 0.f, MaxAbsRelY = 0.f;
		float FinalRelX = 0.f, FinalRelY = 0.f, FinalGap = 0.f;
		float FinalCarYawDeg = 0.f;
		float FinalCarSpeed = 0.f;
		float FinalBallSpeed = 0.f;
		bool bOnRoofAtEnd = false;
	};

	// 2-Achsen-Gegensteuerung, 120 Hz, 1200 Ticks (10 s). relX/relY
	// und relVx/relVy exakt wie im Auftrag (Welt-Rahmen, Dachmitte
	// Auto-Pos + 13.876 in X). Steer-Multiplikator = TurnSign aus
	// MeasureSteerSign(). Dach-Halbausmasse streng: X <= 60, Y <= 43.
	FRoof2Run RunRoof2Axis(const FGains& Gains, int32 SteerSign, int32 ThrottleSign, float InitialBallVelY, int32 DurationTicks)
	{
		FRoof2Run R;
		FString Err;
		const int32 Arena = MakeArena(1.0f, Err);
		if (Arena < 0) return R;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0 || !BFRS::SetCarState(Arena, Car, FVector(-1500.f, 0.f, 17.03f), FQuat::Identity,
			FVector::ZeroVector, FVector::ZeroVector, 33.f))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 60);
		BFRS::FBFRSMappedCar Rest;
		if (!BFRS::GetCarState(Arena, Car, Rest))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.CarRestZ = Rest.Position.Z;
		R.bCarSettled = (Rest.Position.Z > 16.f && Rest.Position.Z < 18.5f && Rest.Velocity.Size() < 10.f);
		const FVector BallPos(Rest.Position.X + HitboxOffsetX, Rest.Position.Y, Rest.Position.Z + RoofTopRelZ + BallRadius);
		if (!BFRS::SetBallState(Arena, BallPos, FQuat::Identity, FVector(0.f, InitialBallVelY, 0.f), FVector::ZeroVector))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.bSetupOk = true;
		for (int32 Tick = 1; Tick <= DurationTicks; ++Tick)
		{
			BFRS::FBFRSMappedCar CarState;
			BFRS::FBFRSBall BallState;
			if (!BFRS::GetCarState(Arena, Car, CarState) || !BFRS::GetBallState(Arena, BallState)) break;
			const float RelX = BallState.Position.X - (CarState.Position.X + HitboxOffsetX);
			const float RelY = BallState.Position.Y - CarState.Position.Y;
			const float RelVx = BallState.Velocity.X - CarState.Velocity.X;
			const float RelVy = BallState.Velocity.Y - CarState.Velocity.Y;
			// ThrottleSign -1: wörtlich kx*(-relX) + dx*(-relVx) (bremst
			// bei Ball vorn). +1: Gas nach (+relX) = Auto holt Ball ein;
			// nur das hielt longitudinal (früherer ctrlNachlauf+1, 9 s).
			const float Throttle = FMath::Clamp(static_cast<float>(ThrottleSign) * (Gains.Kx * RelX + Gains.Dx * RelVx), -1.f, 1.f);
			float Steer = FMath::Clamp(static_cast<float>(SteerSign) * (Gains.Ky * (-RelY) + Gains.Dy * (-RelVy)), -1.f, 1.f);
			if (FMath::Abs(RelY) <= Gains.DeadbandY) Steer = 0.f; // totes Band in Y: kein Lenkeinschlag unter Schwelle
			BFRS::SetCarInput(Arena, Car, Throttle, Steer, 0.f, 0.f, 0.f, false, false, false);
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar PostCar;
			BFRS::FBFRSBall PostBall;
			if (!BFRS::GetCarState(Arena, Car, PostCar) || !BFRS::GetBallState(Arena, PostBall)) break;
			const float PRelX = PostBall.Position.X - (PostCar.Position.X + HitboxOffsetX);
			const float PRelY = PostBall.Position.Y - PostCar.Position.Y;
			const float PGap = PostBall.Position.Z - (PostCar.Position.Z + RoofTopRelZ) - BallRadius;
			R.MaxAbsRelX = FMath::Max(R.MaxAbsRelX, FMath::Abs(PRelX));
			R.MaxAbsRelY = FMath::Max(R.MaxAbsRelY, FMath::Abs(PRelY));
			const bool bOnRoof = FMath::Abs(PRelX) <= 60.f && FMath::Abs(PRelY) <= 43.f && PGap >= -15.f && PGap <= 15.f;
			if (R.RollOffTick < 0 && !bOnRoof) R.RollOffTick = Tick;
			R.FinalRelX = PRelX; R.FinalRelY = PRelY; R.FinalGap = PGap;
			R.FinalCarYawDeg = YawDeg(PostCar.Rotation);
			R.FinalCarSpeed = PostCar.Velocity.Size();
			R.FinalBallSpeed = PostBall.Velocity.Size();
			R.bOnRoofAtEnd = bOnRoof;
		}
		R.bHeld = (R.RollOffTick < 0);
		R.SurvivedSec = R.bHeld ? 10.f : static_cast<float>(R.RollOffTick - 1) / 120.f;
		BFRS::DestroyArena(Arena);
		return R;
	}

	// Fahrzeug-Frame-Regler (letzte Messrunde P12-5): jede Eingabe wird
	// aus dem aktuellen Auto-Frame gerechnet (forward/right/up aus der
	// Rotation), nicht aus Weltachsen. Vorzeichen physikalisch:
	// relFwd > 0 (Ball voran) -> Gas + (Auto holt Ball ein, Vorrunde:
	// ThrottleSign +1 hielt 9 s, -1 verlor in 0.28 s);
	// relRight > 0 (Ball rechts) -> Steer + (Vorzeichen-Sonde: Steer +0.2
	// drehte nach +RS.y, turnSign +1, und right = lokale +Y-Achse).
	struct FVehicleGains { float KpF; float KdF; float KpR; float KdR; float SteerLimit; };

	struct FVehicleRun
	{
		bool bSetupOk = false;
		bool bCarSettled = false;
		float CarRestZ = 0.f;
		int32 RollOffTick = -1; // erster Tick ausserhalb |relFwd|<=60, |relRight|<=43, Gap [-15,15]
		float SurvivedSec = 0.f;
		bool bHeld = false;
		float MaxAbsRelFwd = 0.f, MaxAbsRelRight = 0.f, MaxAbsGap = 0.f;
		float FinalRelFwd = 0.f, FinalRelRight = 0.f, FinalGap = 0.f;
		float FinalCarYawDeg = 0.f;
		float FinalCarSpeed = 0.f;
		float FinalBallSpeed = 0.f;
		bool bOnRoofAtEnd = false;
	};

	FVehicleRun RunRoofVehicleFrame(const FVehicleGains& Gains, float DisturbanceRight, int32 DurationTicks)
	{
		FVehicleRun R;
		FString Err;
		const int32 Arena = MakeArena(1.0f, Err);
		if (Arena < 0) return R;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0 || !BFRS::SetCarState(Arena, Car, FVector(-1500.f, 0.f, 17.03f), FQuat::Identity,
			FVector::ZeroVector, FVector::ZeroVector, 33.f))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 60);
		BFRS::FBFRSMappedCar Rest;
		if (!BFRS::GetCarState(Arena, Car, Rest))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.CarRestZ = Rest.Position.Z;
		R.bCarSettled = (Rest.Position.Z > 16.f && Rest.Position.Z < 18.5f && Rest.Velocity.Size() < 10.f);
		// Dachmitte im Fahrzeug-Frame: forward*13.876 + up*40.085.
		const FVector Fwd = Rest.Rotation.GetForwardVector();
		const FVector Right = Rest.Rotation.GetRightVector();
		const FVector Up = Rest.Rotation.GetUpVector();
		const FVector BallPos = Rest.Position + Fwd * HitboxOffsetX + Up * (RoofTopRelZ + BallRadius);
		const FVector BallVel = Right * DisturbanceRight;
		if (!BFRS::SetBallState(Arena, BallPos, FQuat::Identity, BallVel, FVector::ZeroVector))
		{
			BFRS::DestroyArena(Arena);
			return R;
		}
		R.bSetupOk = true;
		int32 TicksRun = 0;
		for (int32 Tick = 1; Tick <= DurationTicks; ++Tick)
		{
			BFRS::FBFRSMappedCar CarState;
			BFRS::FBFRSBall BallState;
			if (!BFRS::GetCarState(Arena, Car, CarState) || !BFRS::GetBallState(Arena, BallState)) break;
			const FVector F = CarState.Rotation.GetForwardVector();
			const FVector Rt = CarState.Rotation.GetRightVector();
			const float RelFwd = FVector::DotProduct(BallState.Position - (CarState.Position + F * HitboxOffsetX), F);
			const float RelRight = FVector::DotProduct(BallState.Position - CarState.Position, Rt);
			const FVector RelVel = BallState.Velocity - CarState.Velocity;
			const float RelVelFwd = FVector::DotProduct(RelVel, F);
			const float RelVelRight = FVector::DotProduct(RelVel, Rt);
			const float Throttle = FMath::Clamp(Gains.KpF * RelFwd + Gains.KdF * RelVelFwd, -1.f, 1.f);
			const float Steer = FMath::Clamp(Gains.KpR * RelRight + Gains.KdR * RelVelRight, -Gains.SteerLimit, Gains.SteerLimit);
			BFRS::SetCarInput(Arena, Car, Throttle, Steer, 0.f, 0.f, 0.f, false, false, false);
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar PostCar;
			BFRS::FBFRSBall PostBall;
			if (!BFRS::GetCarState(Arena, Car, PostCar) || !BFRS::GetBallState(Arena, PostBall)) break;
			const FVector PF = PostCar.Rotation.GetForwardVector();
			const FVector PRt = PostCar.Rotation.GetRightVector();
			const FVector PU = PostCar.Rotation.GetUpVector();
			const float PRelFwd = FVector::DotProduct(PostBall.Position - (PostCar.Position + PF * HitboxOffsetX), PF);
			const float PRelRight = FVector::DotProduct(PostBall.Position - PostCar.Position, PRt);
			const float PGap = FVector::DotProduct(PostBall.Position - (PostCar.Position + PF * HitboxOffsetX + PU * RoofTopRelZ), PU) - BallRadius;
			R.MaxAbsRelFwd = FMath::Max(R.MaxAbsRelFwd, FMath::Abs(PRelFwd));
			R.MaxAbsRelRight = FMath::Max(R.MaxAbsRelRight, FMath::Abs(PRelRight));
			R.MaxAbsGap = FMath::Max(R.MaxAbsGap, FMath::Abs(PGap));
			const bool bOnRoof = FMath::Abs(PRelFwd) <= 60.f && FMath::Abs(PRelRight) <= 43.f && PGap >= -15.f && PGap <= 15.f;
			if (R.RollOffTick < 0 && !bOnRoof) R.RollOffTick = Tick;
			R.FinalRelFwd = PRelFwd; R.FinalRelRight = PRelRight; R.FinalGap = PGap;
			R.FinalCarYawDeg = YawDeg(PostCar.Rotation);
			R.FinalCarSpeed = PostCar.Velocity.Size();
			R.FinalBallSpeed = PostBall.Velocity.Size();
			R.bOnRoofAtEnd = bOnRoof;
			++TicksRun;
		}
		// Nur bei durchlaufener voller Dauer gilt held; ein Abbruch durch
		// fehlende Zustände darf nicht als gehalten gelten.
		R.bHeld = (R.RollOffTick < 0 && TicksRun >= DurationTicks);
		R.SurvivedSec = R.bHeld ? static_cast<float>(DurationTicks) / 120.f : (R.RollOffTick > 0 ? static_cast<float>(R.RollOffTick - 1) / 120.f : static_cast<float>(TicksRun) / 120.f);
		BFRS::DestroyArena(Arena);
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFProfileContact, TEXT("Blechfussball.Profile.Contact"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFProfileContact::RunTest(const FString& Parameters)
{
	// Roh-BFRS-Arenen mit Saved\BFRocketSim\meshes, RL-Werte 1.0 und der
	// Hitbox des aktiven Profils (P12m: rl_nah = Octane Modus 0).
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	const int32 ActiveMode = GetBFPhysicsProfileData().HitboxMode;
	const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
	FString ExportError;
	if (!TestTrue(TEXT("Mesh-Export"), BFArenaGeometry::ExportRocketSimMesh(Root, ExportError)))
	{
		AddInfo(TEXT("Export-Fehler: ") + ExportError);
		return false;
	}
	FString Err;
	if (!TestTrue(TEXT("BFRS::Init"), BFRS::Init(Root, Err)))
	{
		AddInfo(TEXT("Init-Fehler: ") + Err);
		return false;
	}
	BFRS::SetBallMassScale(1.0f);
	BFRS::SetGravityScale(1.0f);
	BFRS::SetBallHitScale(1.0f);
	BFRS::SetHitboxMode(ActiveMode);

	// P12m Referenzwache (c): Standardprofil rl_nah nutzt die Octane-Hitbox.
	// Die formnahe Huelle (Modus 2) bleibt als Schalter waehlbar, ist aber
	// nicht die Referenz (sie traf den Ball zu tief -> zu steiler Ballflug).
	TestTrue(TEXT("(c) rl_nah HitboxMode = 0 (Octane-Hitbox)"), ActiveMode == 0);
	// Modus 0 muss die belegte Octane-Box sein (RocketSim
	// CAR_CONFIG_OCTANE: 120,507 x 86,6994 x 38,6591, Versatz 13,8757/0/20,755).
	{
		FString ArenaError;
		const int32 Arena = MakeArenaFor(1.0f, 0, ArenaError);
		if (TestTrue(TEXT("(c) Arena Modus 0"), Arena >= 0))
		{
			const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
			if (TestTrue(TEXT("(c) AddOctaneCar Modus 0"), Car >= 0))
			{
				FVector Size, Offset;
				if (TestTrue(TEXT("(c) GetCarHitbox"), BFRS::GetCarHitbox(Arena, Car, Size, Offset)))
				{
					AddInfo(FString::Printf(TEXT("(c) Octane-Hitbox: Size=(%.3f, %.3f, %.3f) Offset=(%.3f, %.3f, %.3f)"), Size.X, Size.Y, Size.Z, Offset.X, Offset.Y, Offset.Z));
					TestTrue(TEXT("(c) Octane-Hitbox 120.507 x 86.699 x 38.659"), (Size - FVector(120.507f, 86.6994f, 38.6591f)).Size() < 0.01f);
					TestTrue(TEXT("(c) Versatz 13.8757 / 0 / 20.755"), (Offset - FVector(13.8757f, 0.f, 20.755f)).Size() < 0.01f);
				}
			}
			BFRS::DestroyArena(Arena);
		}
		else AddInfo(TEXT("(c) Arena-Fehler: ") + ArenaError);
	}

	// P12m Referenzwache (d): Die Huelle (Modus 2) muss in den
	// Kontaktwerten von der Octane-Box abweichen - sonst haetten die
	// frueheren Messungen den Fehler erkannt (sie pinnten Modus 0 als
	// "Octane-Referenz", waehrend rl_nah laengst Modus 2 war).
	// Zentralschuss, Ball (0,0,93.15), Auto (-400,0,17.03), gleiche Arena:
	// gemessen (roter Lauf P12m) 1400: Huelle 19,51 Grad / 1460,9 vs Octane
	// 17,47 / 1797,5; 2200: Huelle 20,51 / 2179,3 vs Octane 18,18 / 2834,4.
	// Die Huelle trifft an der niedrigen Nase: ~2 Grad steiler und 19-23 %
	// weniger Balltempo.
	for (const float Speed : { 1400.f, 2200.f })
	{
		const FHitMeasurement R0 = RunHit(FVector(-400.f, 0.f, 17.03f), FVector(Speed, 0.f, 0.f), 0.f, FVector(0.f, 0.f, 93.15f), 0);
		const FHitMeasurement R2 = RunHit(FVector(-400.f, 0.f, 17.03f), FVector(Speed, 0.f, 0.f), 0.f, FVector(0.f, 0.f, 93.15f), 2);
		if (TestTrue(FString::Printf(TEXT("(d) Octane %.0f: Kontakt"), Speed), R0.bContact)
			&& TestTrue(FString::Printf(TEXT("(d) Huelle %.0f: Kontakt"), Speed), R2.bContact))
		{
			const float Elev0 = ElevationDeg(R0.BallVelAtContact);
			const float Spd0 = R0.BallVelAtContact.Size();
			const float Elev2 = ElevationDeg(R2.BallVelAtContact);
			const float Spd2 = R2.BallVelAtContact.Size();
			AddInfo(FString::Printf(TEXT("(d) Zentral %.0f Octane: elev=%.2f Grad speed=%.1f carAngVelPost=%.4f | Huelle Modus 2: elev=%.2f Grad speed=%.1f carAngVelPost=%.4f"),
				Speed, Elev0, Spd0, R0.CarAngVelPost, Elev2, Spd2, R2.CarAngVelPost));
			TestTrue(FString::Printf(TEXT("(d) Huelle %.0f: hoehenwinkel > Octane + 1,5 Grad"), Speed), Elev2 > Elev0 + 1.5f);
			TestTrue(FString::Printf(TEXT("(d) Huelle %.0f: Balltempo < Octane - 100 uu/s"), Speed), Spd2 < Spd0 - 100.f);
		}
	}

	// Referenzwache (b): rl_nah/Octane-Roharena == Modus 0 (dieselbe Konfiguration).
	{
		FString ArenaError;
		const int32 Arena = MakeArena(1.0f, ArenaError);
		if (TestTrue(TEXT("(b) Arena Modus 0"), Arena >= 0))
		{
			const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
			if (TestTrue(TEXT("(b) AddOctaneCar Modus 0"), Car >= 0))
			{
				FVector Size, Offset;
				if (TestTrue(TEXT("(b) GetCarHitbox"), BFRS::GetCarHitbox(Arena, Car, Size, Offset)))
				{
					AddInfo(FString::Printf(TEXT("(b) Modus0 Hitbox: Size=(%.3f, %.3f, %.3f) Offset=(%.3f, %.3f, %.3f)"), Size.X, Size.Y, Size.Z, Offset.X, Offset.Y, Offset.Z));
					TestTrue(TEXT("(b) Hitbox 120.507 x 86.699 x 38.659"), (Size - FVector(120.507f, 86.699f, 38.659f)).Size() < 0.01f);
					TestTrue(TEXT("(b) Versatz 13.876/0/20.755"), (Offset - FVector(13.876f, 0.f, 20.755f)).Size() < 0.01f);
				}
				FVector Inv;
				if (TestTrue(TEXT("(b) GetCarInvInertiaDiag"), BFRS::GetCarInvInertiaDiag(Arena, Car, Inv)))
				{
					AddInfo(FString::Printf(TEXT("(b) Modus0 invInertiaDiag: (%.6f, %.6f, %.6f)"), Inv.X, Inv.Y, Inv.Z));
					TestTrue(TEXT("(b) Octane-Traegheit +-1%"),
						FMath::Abs(Inv.X - 0.018564f) <= 0.01f * 0.018564f &&
						FMath::Abs(Inv.Y - 0.010434f) <= 0.01f * 0.010434f &&
						FMath::Abs(Inv.Z - 0.007582f) <= 0.01f * 0.007582f);
				}
			}
			BFRS::DestroyArena(Arena);
		}
		else AddInfo(TEXT("(b) Arena-Fehler: ") + ArenaError);
	}

	// 1. Zentraler Treffer: Auto (-400,0,17.03) -> Ball (0,0,93.15).
	{
		struct FCfg { float Speed; float Throttle; };
		const FCfg Cfgs[] = { { 500.f, 0.f }, { 1400.f, 0.f }, { 2200.f, 0.f }, { 1400.f, 1.f } };
		for (const FCfg& Cfg : Cfgs)
		{
			const FHitMeasurement R = RunHit(FVector(-400.f, 0.f, 17.03f), FVector(Cfg.Speed, 0.f, 0.f), Cfg.Throttle, FVector(0.f, 0.f, 93.15f));
			AddInfo(FString::Printf(TEXT("P12-3 Zentral speed=%.0f throttle=%.0f contactTick=%d carVelPre=(%.1f, %.1f, %.1f) carVelPost=(%.1f, %.1f, %.1f) ballVelContact=(%.1f, %.1f, %.1f) ballSpeed=%.1f ballVel+6=(%.1f, %.1f, %.1f) ballSpeed+6=%.1f elev=%.2f lat=%.2f maxH3s=%.2f ballX+1s=%.2f carAngVelPost=%.4f finalCarPos=(%.1f, %.1f, %.1f) finalCarVel=(%.1f, %.1f, %.1f)"),
				Cfg.Speed, Cfg.Throttle, R.ContactTick,
				R.CarVelPre.X, R.CarVelPre.Y, R.CarVelPre.Z,
				R.CarVelPost.X, R.CarVelPost.Y, R.CarVelPost.Z,
				R.BallVelAtContact.X, R.BallVelAtContact.Y, R.BallVelAtContact.Z,
				R.BallVelAtContact.Size(),
				R.BallVelAtPlus6.X, R.BallVelAtPlus6.Y, R.BallVelAtPlus6.Z, R.BallVelAtPlus6.Size(),
				ElevationDeg(R.BallVelAtContact), LateralDeg(R.BallVelAtContact),
				R.MaxHeight3s, R.BallPosAtPlus120.X, R.CarAngVelPost,
				R.FinalCarPos.X, R.FinalCarPos.Y, R.FinalCarPos.Z,
				R.FinalCarVel.X, R.FinalCarVel.Y, R.FinalCarVel.Z));
			TestTrue(FString::Printf(TEXT("Zentral %.0f/thr %.0f: Arena"), Cfg.Speed, Cfg.Throttle), R.bArenaOk);
			// 500 ausrollend: gemessen kommt das Auto vor dem Ball zum
			// Stehen (Reibung) - kein Kontakt ist selbst ein Messwert,
			// daher nur Endzustand pruefen statt Kontakt zu erzwingen.
			if (Cfg.Speed != 500.f)
				TestTrue(FString::Printf(TEXT("Zentral %.0f/thr %.0f: Kontakt gefunden"), Cfg.Speed, Cfg.Throttle), R.bContact);
			else
				TestTrue(TEXT("Zentral 500/thr 0: Endzustand endlich"), IsFiniteVec(R.FinalCarPos) && IsFiniteVec(R.FinalCarVel));
			if (R.bContact)
			{
				TestTrue(FString::Printf(TEXT("Zentral %.0f/thr %.0f: Werte endlich"), Cfg.Speed, Cfg.Throttle),
					IsFiniteVec(R.BallVelAtContact) && IsFiniteVec(R.CarVelPost) && IsFiniteF(R.MaxHeight3s) && IsFiniteF(R.CarAngVelPost));
				TestTrue(FString::Printf(TEXT("Zentral %.0f/thr %.0f: BallTempo > 50"), Cfg.Speed, Cfg.Throttle), R.BallVelAtContact.Size() > 50.f);
				// Referenzwache (a): 1400 ausrollend und 1400 mit Throttle 1.
				// P12-3-Referenz (Octane): 17,47 Grad / 1797,5 uu/s (ausrollend)
				// bzw. 17,24 Grad / 1938,8 uu/s (Throttle 1). Fenster statt
				// Punktwert: die Huelle lag mit 19,51 Grad / 1460,9 uu/s ausserhalb.
				if (Cfg.Speed == 1400.f)
				{
					const float Elev = ElevationDeg(R.BallVelAtContact);
					const float Spd = R.BallVelAtContact.Size();
					AddInfo(FString::Printf(TEXT("(a) Zentral 1400/thr %.0f: elev=%.2f Grad speed=%.1f"), Cfg.Throttle, Elev, Spd));
					TestTrue(FString::Printf(TEXT("(a) Zentral 1400/thr %.0f: Hoehenwinkel %.2f Grad in 16..19"), Cfg.Throttle, Elev), Elev >= 16.f && Elev <= 19.f);
					TestTrue(FString::Printf(TEXT("(a) Zentral 1400/thr %.0f: Balltempo %.1f uu/s in 1700..2000"), Cfg.Throttle, Spd), Spd >= 1700.f && Spd <= 2000.f);
				}
			}
		}
	}

	// 2. Aussermittig: yOff 20/35/45, Tempo 1400 ausrollend.
	for (const float YOff : { 20.f, 35.f, 45.f })
	{
		const FHitMeasurement R = RunHit(FVector(-400.f, YOff, 17.03f), FVector(1400.f, 0.f, 0.f), 0.f, FVector(0.f, 0.f, 93.15f));
		AddInfo(FString::Printf(TEXT("P12-3 Aussermittig yOff=%.0f contactTick=%d carVelPre=(%.1f, %.1f, %.1f) carVelPost=(%.1f, %.1f, %.1f) ballVelContact=(%.1f, %.1f, %.1f) ballSpeed=%.1f elev=%.2f lat=%.2f maxH3s=%.2f carAngVelPost=%.4f"),
			YOff, R.ContactTick,
			R.CarVelPre.X, R.CarVelPre.Y, R.CarVelPre.Z,
			R.CarVelPost.X, R.CarVelPost.Y, R.CarVelPost.Z,
			R.BallVelAtContact.X, R.BallVelAtContact.Y, R.BallVelAtContact.Z,
			R.BallVelAtContact.Size(), ElevationDeg(R.BallVelAtContact), LateralDeg(R.BallVelAtContact),
			R.MaxHeight3s, R.CarAngVelPost));
		TestTrue(FString::Printf(TEXT("Aussermittig %.0f: Kontakt"), YOff), R.bContact);
		if (R.bContact) TestTrue(FString::Printf(TEXT("Aussermittig %.0f: Werte endlich"), YOff), IsFiniteVec(R.BallVelAtContact) && IsFiniteF(R.MaxHeight3s));
	}

	// 3. Hoher/Dach-Kanten-Treffer: Ball (0,0,140) / (0,0,160), Auto 1400 ausrollend.
	for (const float BallZ : { 140.f, 160.f })
	{
		const FHitMeasurement R = RunHit(FVector(-400.f, 0.f, 17.03f), FVector(1400.f, 0.f, 0.f), 0.f, FVector(0.f, 0.f, BallZ));
		AddInfo(FString::Printf(TEXT("P12-3 DachKante ballZ=%.0f contactTick=%d carVelPre=(%.1f, %.1f, %.1f) carVelPost=(%.1f, %.1f, %.1f) ballVelContact=(%.1f, %.1f, %.1f) ballSpeed=%.1f elev=%.2f lat=%.2f maxH3s=%.2f ballPosContact=(%.1f, %.1f, %.1f) carAngVelPost=%.4f"),
			BallZ, R.ContactTick,
			R.CarVelPre.X, R.CarVelPre.Y, R.CarVelPre.Z,
			R.CarVelPost.X, R.CarVelPost.Y, R.CarVelPost.Z,
			R.BallVelAtContact.X, R.BallVelAtContact.Y, R.BallVelAtContact.Z,
			R.BallVelAtContact.Size(), ElevationDeg(R.BallVelAtContact), LateralDeg(R.BallVelAtContact),
			R.MaxHeight3s, R.BallPosAtContact.X, R.BallPosAtContact.Y, R.BallPosAtContact.Z, R.CarAngVelPost));
		TestTrue(FString::Printf(TEXT("DachKante %.0f: Kontakt"), BallZ), R.bContact);
		if (R.bContact) TestTrue(FString::Printf(TEXT("DachKante %.0f: Werte endlich"), BallZ), IsFiniteVec(R.BallVelAtContact) && IsFiniteF(R.MaxHeight3s));
	}

	// 4. Dach-Balancing (P12-5).
	{
		struct FRoofCfg { FString Name; bool bThrottleCtrl; int32 CtrlSign; bool bSteerCtrl; int32 SteerSign; float BallVelY; int32 DurationTicks; };
		const FRoofCfg Cfgs[] =
		{
			{ FString(TEXT("passiv")), false, 0, false, 0, 0.f, 600 },          // 5 s, keine Eingabe
			{ FString(TEXT("ctrlVorzeichen-1")), true, -1, false, 0, 0.f, 1200 }, // 10 s, wörtlich -k*relX - d*relVx
			{ FString(TEXT("ctrlNachlauf+1")), true, 1, false, 0, 0.f, 1200 },    // 10 s, +k*relX + d*relVx
			{ FString(TEXT("stoerungPassiv")), false, 0, false, 0, 20.f, 1200 },  // 10 s, Ball +20 uu/s in RS.y
			{ FString(TEXT("stoerungCtrlSteer+1")), true, 1, true, 1, 20.f, 1200 },   // 10 s, Throttle + Steer-Regler (+)
			{ FString(TEXT("stoerungCtrlSteer-1")), true, 1, true, -1, 20.f, 1200 }, // 10 s, Throttle + Steer-Regler (-)
		};
		for (const FRoofCfg& Cfg : Cfgs)
		{
			const FRoofRun R = RunRoof(Cfg.bThrottleCtrl, Cfg.CtrlSign, Cfg.bSteerCtrl, Cfg.SteerSign, Cfg.BallVelY, Cfg.DurationTicks);
			AddInfo(FString::Printf(TEXT("P12-5 Dach %s ballVelY=%.0f ticks=%d carRestZ=%.2f settled=%d rollOffTick=%d rollOffTime=%.2fs speedAtLeave=%.1f finalRel=(%.2f, %.2f) finalGap=%.2f maxAbsRelX=%.2f maxAbsRelY=%.2f onRoofAtEnd=%d stayedWithinLimits=%d numOnRoofTicks=%d finalBallSpeed=%.1f finalCarAngVel=%.4f"),
				*Cfg.Name, Cfg.BallVelY, Cfg.DurationTicks, R.CarRestZ, R.bCarSettled ? 1 : 0,
				R.RollOffTick, R.RollOffTimeSec, R.SpeedAtLeave,
				R.FinalRelX, R.FinalRelY, R.FinalGap, R.MaxAbsRelX, R.MaxAbsRelY,
				R.bOnRoofAtEnd ? 1 : 0, R.bStayedWithinLimits ? 1 : 0, R.NumOnRoofTicks,
				R.FinalBallSpeed, R.FinalCarAngVel));
			TestTrue(FString::Printf(TEXT("Dach %s: Setup"), *Cfg.Name), R.bSetupOk);
			TestTrue(FString::Printf(TEXT("Dach %s: Auto aufgesetzt"), *Cfg.Name), R.bCarSettled);
			TestTrue(FString::Printf(TEXT("Dach %s: Werte endlich"), *Cfg.Name), IsFiniteF(R.FinalRelX) && IsFiniteF(R.FinalRelY) && IsFiniteF(R.FinalGap) && IsFiniteF(R.MaxAbsRelX) && IsFiniteF(R.MaxAbsRelY));
		}
	}

	// 5. Kein kuenstliches Wegschleudern bei Beruehrung: Ball 2 uu ueber dem
	// Dach, Vel (0,0,-10) auf stehendes Auto. BallHitExtraForceScale 0.3 und 1.0.
	for (const float HitScale : { 0.3f, 1.0f })
	{
		const FDropRun R = RunDrop(HitScale);
		AddInfo(FString::Printf(TEXT("P12-5 Sanft beruehren ballHitScale=%.2f contactTick=%d ballVelPre=(%.1f, %.1f, %.1f) ballVelPost=(%.1f, %.1f, %.1f) ballDelta=(%.1f, %.1f, %.1f) |deltaV|=%.2f ballVel+6=(%.1f, %.1f, %.1f) carAngVelPost=%.4f ballAngVelPost=%.4f minGap=%.2f finalBallPos=(%.1f, %.1f, %.1f) finalBallVel=(%.1f, %.1f, %.1f) finalGap=%.2f finalRel=(%.2f, %.2f)"),
			HitScale, R.ContactTick,
			R.BallVelPre.X, R.BallVelPre.Y, R.BallVelPre.Z,
			R.BallVelPost.X, R.BallVelPost.Y, R.BallVelPost.Z,
			R.BallDelta.X, R.BallDelta.Y, R.BallDelta.Z, R.BallDelta.Size(),
			R.BallVelPlus6.X, R.BallVelPlus6.Y, R.BallVelPlus6.Z, R.CarAngVelPost, R.BallAngVelPost,
			R.MinGap, R.FinalBallPos.X, R.FinalBallPos.Y, R.FinalBallPos.Z,
			R.FinalBallVel.X, R.FinalBallVel.Y, R.FinalBallVel.Z, R.FinalGap, R.FinalRelX, R.FinalRelY));
		TestTrue(FString::Printf(TEXT("Sanft beruehren scale %.2f: Setup"), HitScale), R.bSetupOk);
		TestTrue(FString::Printf(TEXT("Sanft beruehren scale %.2f: Kontakt"), HitScale), R.bContact);
		if (R.bContact) TestTrue(FString::Printf(TEXT("Sanft beruehren scale %.2f: Werte endlich"), HitScale), IsFiniteVec(R.BallVelPost) && IsFiniteVec(R.BallDelta));
	}

	// 6. Dach balancieren mit 2-Achsen-Gegensteuerung (Folgeauftrag P12-5).
	// 6a. Steer-Vorzeichen in der Roh-BFRS-Arena klären.
	const FSteerProbe Probe = MeasureSteerSign();
	AddInfo(FString::Printf(TEXT("P12-5 2-Achsen Steer-Vorzeichen steer=+0.2 throttle=0.3 ticks=60 turnSign=%d deltaY=%.2f deltaYaw=%.2f startY=%.2f endY=%.2f startX=%.2f endX=%.2f startYaw=%.2f endYaw=%.2f"),
		Probe.TurnSign, Probe.DeltaY, Probe.DeltaYawDeg, Probe.StartY, Probe.EndY, Probe.StartX, Probe.EndX, Probe.StartYawDeg, Probe.EndYawDeg));
	TestTrue(TEXT("2-Achsen Steer-Vorzeichen: Messung ok"), Probe.bOk && Probe.TurnSign != 0 && IsFiniteF(Probe.DeltaY) && IsFiniteF(Probe.DeltaYawDeg));
	const int32 SteerSign = Probe.TurnSign != 0 ? Probe.TurnSign : 1;
	// 6b. Kombinierter Regler, 10 s. Zuerst wörtlich mit ThrottleSign -1
	// (kx*(-relX) + dx*(-relVx)), dann mit +1 (Auto holt Ball ein) –
	// nur +1 hielt longitudinal (früherer ctrlNachlauf+1). So wird die
	// Steer-Wirkung nicht durch ein falsch vorzeichenbehaftetes X
	// verdeckt.
	{
		struct FGainCfg { FString Name; FGains Gains; };
		const FGainCfg NegCfgs[] =
		{
			{ FString(TEXT("weich")),  { 0.04f, 0.02f, 0.05f, 0.02f } },
			{ FString(TEXT("mittel")), { 0.06f, 0.03f, 0.10f, 0.04f } },
			{ FString(TEXT("stark")),  { 0.10f, 0.05f, 0.15f, 0.06f } },
			{ FString(TEXT("XstarkYweich")), { 0.08f, 0.04f, 0.08f, 0.03f, 0.f } },
			{ FString(TEXT("sehrWeichSteer")), { 0.05f, 0.02f, 0.02f, 0.01f, 0.f } },
			{ FString(TEXT("totesBand10")), { 0.06f, 0.03f, 0.06f, 0.02f, 10.f } },
		};
		const FGainCfg PosCfgs[] =
		{
			{ FString(TEXT("mittel")), { 0.06f, 0.03f, 0.10f, 0.04f } },
			{ FString(TEXT("sehrWeichSteer")), { 0.05f, 0.02f, 0.02f, 0.01f, 0.f } },
			{ FString(TEXT("totesBand10")), { 0.06f, 0.03f, 0.06f, 0.02f, 10.f } },
		};
		bool bAnyHeld = false;
		bool bHaveBest = false;
		FGains BestGains; int32 BestThrottleSign = 0; FString BestName; FRoof2Run BestRun;
		auto RunAndLog = [&](const FString& Label, const FGains& G, int32 ThrottleSign, float VelY)
		{
			const FRoof2Run R = RunRoof2Axis(G, SteerSign, ThrottleSign, VelY, 1200);
			AddInfo(FString::Printf(TEXT("P12-5 2-Achsen %s steerSign=%d throttleSign=%d kx=%.2f dx=%.2f ky=%.2f dy=%.2f deadbandY=%.1f ballVelY=%.0f held=%d survived=%.2fs rollOffTick=%d maxAbsRelX=%.2f maxAbsRelY=%.2f finalRel=(%.2f, %.2f) finalGap=%.2f finalCarYaw=%.2f finalCarSpeed=%.1f finalBallSpeed=%.1f onRoofAtEnd=%d carRestZ=%.2f settled=%d"),
				*Label, SteerSign, ThrottleSign, G.Kx, G.Dx, G.Ky, G.Dy, G.DeadbandY, VelY,
				R.bHeld ? 1 : 0, R.SurvivedSec, R.RollOffTick, R.MaxAbsRelX, R.MaxAbsRelY,
				R.FinalRelX, R.FinalRelY, R.FinalGap, R.FinalCarYawDeg, R.FinalCarSpeed, R.FinalBallSpeed,
				R.bOnRoofAtEnd ? 1 : 0, R.CarRestZ, R.bCarSettled ? 1 : 0));
			TestTrue(FString::Printf(TEXT("2-Achsen %s: Setup"), *Label), R.bSetupOk);
			TestTrue(FString::Printf(TEXT("2-Achsen %s: Auto aufgesetzt"), *Label), R.bCarSettled);
			TestTrue(FString::Printf(TEXT("2-Achsen %s: Werte endlich"), *Label),
				IsFiniteF(R.FinalRelX) && IsFiniteF(R.FinalRelY) && IsFiniteF(R.FinalGap) && IsFiniteF(R.MaxAbsRelX) && IsFiniteF(R.MaxAbsRelY) && IsFiniteF(R.FinalCarYawDeg) && IsFiniteF(R.FinalCarSpeed));
			if (R.bHeld) bAnyHeld = true;
			if (!bHaveBest || (R.bHeld && !BestRun.bHeld) || (R.bHeld == BestRun.bHeld && R.SurvivedSec > BestRun.SurvivedSec)
				|| (R.bHeld == BestRun.bHeld && R.SurvivedSec == BestRun.SurvivedSec && R.MaxAbsRelY < BestRun.MaxAbsRelY))
			{
				bHaveBest = true; BestGains = G; BestThrottleSign = ThrottleSign; BestName = Label; BestRun = R;
			}
		};
		for (const FGainCfg& Cfg : NegCfgs) RunAndLog(Cfg.Name, Cfg.Gains, -1, 0.f);
		for (const FGainCfg& Cfg : PosCfgs) RunAndLog(Cfg.Name + TEXT(" thr+1"), Cfg.Gains, 1, 0.f);
		if (bAnyHeld)
		{
			TestTrue(TEXT("2-Achsen: mindestens ein Regelsatz haelt 10 s auf dem Dach"), true);
		}
		else
		{
			AddInfo(TEXT("P12-5 2-Achsen: kein Regelsatz hielt 10 s auf dem Dach (Zahlen oben)"));
		}
		// 6c. Leichte seitliche Stoerung (+20 uu/s RS.y) mit dem besten Regler.
		if (bHaveBest)
		{
			RunAndLog(BestName + TEXT(" Stoerung+20"), BestGains, BestThrottleSign, 20.f);
		}
	}

	// 6d. Fahrzeug-Frame-Regler (letzte Messrunde P12-5): relFwd/relRight
	// jeden Tick aus der aktuellen Auto-Rotation (forward/right), nicht
	// aus Weltachsen. Vorzeichen physikalisch hergeleitet: Ball vorn
	// (relFwd > 0) -> Gas + (Auto holt Ball ein; Vorrunde: ThrottleSign
	// +1 hielt 3.4-8.0 s, -1 verlor in 0.28 s). Ball rechts
	// (relRight > 0) -> Steer + (Sonde 6a: Steer +0.2 drehte nach
	// +RS.y = lokale right, turnSign +1). Dachmitte lokal
	// forward*13.876 + up*40.085; Grenzen |relFwd|<=60, |relRight|<=43,
	// Gap [-15, 15].
	AddInfo(TEXT("P12-5 Fahrzeug-Frame Vorzeichen: throttleSign=+1 (relFwd>0 -> Gas+, aus Vorrunde bewiesen) steerSign=+1 (relRight>0 -> Steer+, Sonde 6a) Dachmitte lokal forward*13.876+up*40.085"));
	{
		struct FVehicleCfg { FString Name; FVehicleGains Gains; };
		const FVehicleCfg Cfgs[] =
		{
			{ FString(TEXT("weich")),       { 0.04f, 0.02f, 0.05f, 0.02f, 1.0f } },
			{ FString(TEXT("mittel")),      { 0.08f, 0.04f, 0.10f, 0.05f, 1.0f } },
			{ FString(TEXT("stark")),       { 0.12f, 0.06f, 0.15f, 0.08f, 1.0f } },
			{ FString(TEXT("mittelSteer05")), { 0.08f, 0.04f, 0.10f, 0.05f, 0.5f } },
			{ FString(TEXT("weichSteer05")),  { 0.04f, 0.02f, 0.15f, 0.08f, 0.5f } },
		};
		bool bAnyHeld = false;
		bool bHaveBest = false;
		FVehicleGains BestGains; FString BestName; FVehicleRun BestRun;
		auto RunAndLog = [&](const FString& Label, const FVehicleGains& G, float Disturbance)
		{
			const FVehicleRun R = RunRoofVehicleFrame(G, Disturbance, 1200);
			AddInfo(FString::Printf(TEXT("P12-5 Fahrzeug-Frame %s kpF=%.2f kdF=%.2f kpR=%.2f kdR=%.2f steerLimit=%.1f disturbanceRight=%.0f held=%d survived=%.2fs rollOffTick=%d maxAbsRelFwd=%.2f maxAbsRelRight=%.2f maxAbsGap=%.2f finalRel=(%.2f, %.2f) finalGap=%.2f finalCarYaw=%.2f finalCarSpeed=%.1f finalBallSpeed=%.1f onRoofAtEnd=%d carRestZ=%.2f settled=%d"),
				*Label, G.KpF, G.KdF, G.KpR, G.KdR, G.SteerLimit, Disturbance,
				R.bHeld ? 1 : 0, R.SurvivedSec, R.RollOffTick, R.MaxAbsRelFwd, R.MaxAbsRelRight, R.MaxAbsGap,
				R.FinalRelFwd, R.FinalRelRight, R.FinalGap, R.FinalCarYawDeg, R.FinalCarSpeed, R.FinalBallSpeed,
				R.bOnRoofAtEnd ? 1 : 0, R.CarRestZ, R.bCarSettled ? 1 : 0));
			TestTrue(FString::Printf(TEXT("Fahrzeug-Frame %s: Setup"), *Label), R.bSetupOk);
			TestTrue(FString::Printf(TEXT("Fahrzeug-Frame %s: Auto aufgesetzt"), *Label), R.bCarSettled);
			TestTrue(FString::Printf(TEXT("Fahrzeug-Frame %s: Werte endlich"), *Label),
				IsFiniteF(R.FinalRelFwd) && IsFiniteF(R.FinalRelRight) && IsFiniteF(R.FinalGap) && IsFiniteF(R.MaxAbsRelFwd) && IsFiniteF(R.MaxAbsRelRight) && IsFiniteF(R.MaxAbsGap) && IsFiniteF(R.FinalCarYawDeg) && IsFiniteF(R.FinalCarSpeed));
			if (R.bHeld) bAnyHeld = true;
			if (!bHaveBest || (R.bHeld && !BestRun.bHeld) || (R.bHeld == BestRun.bHeld && R.SurvivedSec > BestRun.SurvivedSec)
				|| (R.bHeld == BestRun.bHeld && R.SurvivedSec == BestRun.SurvivedSec && R.MaxAbsRelRight < BestRun.MaxAbsRelRight))
			{
				bHaveBest = true; BestGains = G; BestName = Label; BestRun = R;
			}
		};
		for (const FVehicleCfg& Cfg : Cfgs) RunAndLog(Cfg.Name, Cfg.Gains, 0.f);
		if (bAnyHeld)
		{
			TestTrue(TEXT("Fahrzeug-Frame: mindestens ein Regelsatz haelt 10 s auf dem Dach"), true);
		}
		else
		{
			AddInfo(TEXT("P12-5 Fahrzeug-Frame: kein Regelsatz hielt 10 s auf dem Dach (Zahlen oben)"));
		}
		// 6e. Ideale Prüfung: +20 uu/s Störung in right-Richtung mit
		// dem besten Satz (held zuerst, dann Überlebenszeit).
		if (bHaveBest)
		{
			RunAndLog(BestName + TEXT(" StoerungRight+20"), BestGains, 20.f);
		}
	}

	// Zustand zuruecksetzen.
	BFRS::SetBallMassScale(1.0f);
	BFRS::SetGravityScale(1.0f);
	BFRS::SetBallHitScale(1.0f);
	SetBFHitboxMode(BFConfig::HitboxModeDefault);
	BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	return true;
}
