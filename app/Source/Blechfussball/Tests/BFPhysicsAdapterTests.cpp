// P5b - RocketSim-Adapter (FBFPhysicsRocketSim, IBFPhysics).
// Alle Zustände in BF-Koordinaten (UU): X = Länge (Tore +-5120, P13 Originalmass),
// Y = Breite, Z = Höhe. Jeder Test erzeugt eine eigene Arena; Init ist
// prozessweit einmalig (BFRS::Init gibt bei gültigem Mesh true zurück).
#include "../BFPhysicsRocketSim.h"
#include "../BFArenaGeometry.h"
#include "../BFCarCatalog.h"
#include "../BFConfig.h"
#include "../BFDebug.h"
#include "../BFProfile.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

namespace
{
	constexpr float Dt120 = 1.f / 120.f;

	FBFInput MakeInput(float Throttle, float Steer, float Pitch, float Yaw, float Roll,
		bool Jump = false, bool Boost = false, bool Drift = false)
	{
		return FBFInput(Throttle, Steer, Jump, Boost, Drift, 0.f, Pitch, Yaw, Roll);
	}

	// P11-3: Hitbox-Modus VOR AddCar pinnen (AddOctaneCar liest das BFRS-
	// Global; Init ist prozessweit einmalig, daher hier und nicht in Init).
	// Standard der bestehenden Tests: Modus 0 = Octane, damit die
	// Referenzwerte unveraendert bleiben. Der HitboxMode-Test nutzt
	// EnsureReadyMode(..., 1) bzw. eigene BFRS-Arenen.
	bool EnsureReadyMode(FBFPhysicsRocketSim& Phys, FString& Err, int32 Mode)
	{
		SetBFHitboxMode(Mode);
		BFRS::SetHitboxMode(Mode);
		const bool bOk = Phys.Init(Err) && Phys.AddCar(0, 0);
		SetBFHitboxMode(BFConfig::HitboxModeDefault);
		BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
		return bOk;
	}

	bool EnsureReady(FBFPhysicsRocketSim& Phys, FString& Err)
	{
		return EnsureReadyMode(Phys, Err, 0);
	}

	void StepSeconds(FBFPhysicsRocketSim& Phys, float Seconds)
	{
		for (int32 i = 0; i < FMath::RoundToInt(Seconds * 120.f); ++i) Phys.Step(Dt120);
	}

	// Auto auf den Boden stellen und zur Ruhe kommen lassen.
	bool PlaceOnGround(FBFPhysicsRocketSim& Phys, const FVector& Pos)
	{
		FBFPhysCarState S;
		S.Slot = 0; S.Team = 0; S.Pos = Pos; S.Rot = FQuat::Identity;
		S.Vel = FVector::ZeroVector; S.AngVel = FVector::ZeroVector; S.Boost = 33.f;
		if (!Phys.SetCarState(0, S)) return false;
		Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f));
		StepSeconds(Phys, 0.5f);
		return true;
	}

	bool PlaceInAir(FBFPhysicsRocketSim& Phys, const FVector& Pos)
	{
		FBFPhysCarState S;
		S.Slot = 0; S.Team = 0; S.Pos = Pos; S.Rot = FQuat::Identity;
		S.Vel = FVector::ZeroVector; S.AngVel = FVector::ZeroVector; S.Boost = 33.f;
		return Phys.SetCarState(0, S);
	}

	float YawDegOf(const FQuat& Rot)
	{
		const FVector Forward = Rot.RotateVector(FVector(1.f, 0.f, 0.f));
		return FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterCoordRoundtrip, TEXT("Blechfussball.Adapter.CoordinateRoundtrip"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterCoordRoundtrip::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }

	const FQuat Rot = FQuat(FRotator(20.f, 30.f, 10.f));
	FBFPhysCarState In;
	In.Slot = 0; In.Team = 0; In.Pos = FVector(1000.f, -2000.f, 50.f); In.Rot = Rot;
	In.Vel = FVector(300.f, -400.f, 100.f); In.AngVel = FVector(1.f, -2.f, 0.5f); In.Boost = 42.f;
	TestTrue(TEXT("SetCarState"), Phys.SetCarState(0, In));
	FBFPhysCarState Out;
	TestTrue(TEXT("GetCarState"), Phys.GetCarState(0, Out));
	TestTrue(TEXT("Car Pos Roundtrip +-0.1"), (Out.Pos - In.Pos).Size() <= 0.1f);
	TestTrue(TEXT("Car Vel Roundtrip +-0.1"), (Out.Vel - In.Vel).Size() <= 0.1f);
	TestTrue(TEXT("Car AngVel Roundtrip +-0.1"), (Out.AngVel - In.AngVel).Size() <= 0.1f);
	// Orientierung über Basisvektoren (kein Euler-Vergleich): jede lokale Achse muss übereinstimmen.
	TestTrue(TEXT("Car Basis X"), (Out.Rot.RotateVector(FVector(1.f, 0.f, 0.f)) - In.Rot.RotateVector(FVector(1.f, 0.f, 0.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Car Basis Y"), (Out.Rot.RotateVector(FVector(0.f, 1.f, 0.f)) - In.Rot.RotateVector(FVector(0.f, 1.f, 0.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Car Basis Z"), (Out.Rot.RotateVector(FVector(0.f, 0.f, 1.f)) - In.Rot.RotateVector(FVector(0.f, 0.f, 1.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Car Boost"), FMath::Abs(Out.Boost - 42.f) <= 0.1f);

	FBFPhysBallState BallIn;
	BallIn.Pos = FVector(-1234.f, 2345.f, 93.f); BallIn.Rot = FQuat(FRotator(-10.f, 80.f, 25.f));
	BallIn.Vel = FVector(-1000.f, 500.f, -250.f); BallIn.AngVel = FVector(0.5f, 0.25f, -1.f);
	TestTrue(TEXT("SetBallState"), Phys.SetBallState(BallIn));
	FBFPhysBallState BallOut;
	TestTrue(TEXT("GetBallState"), Phys.GetBallState(BallOut));
	TestTrue(TEXT("Ball Pos Roundtrip +-0.1"), (BallOut.Pos - BallIn.Pos).Size() <= 0.1f);
	TestTrue(TEXT("Ball Vel Roundtrip +-0.1"), (BallOut.Vel - BallIn.Vel).Size() <= 0.1f);
	TestTrue(TEXT("Ball Basis X"), (BallOut.Rot.RotateVector(FVector(1.f, 0.f, 0.f)) - BallIn.Rot.RotateVector(FVector(1.f, 0.f, 0.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Ball Basis Y"), (BallOut.Rot.RotateVector(FVector(0.f, 1.f, 0.f)) - BallIn.Rot.RotateVector(FVector(0.f, 1.f, 0.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Ball Basis Z"), (BallOut.Rot.RotateVector(FVector(0.f, 0.f, 1.f)) - BallIn.Rot.RotateVector(FVector(0.f, 0.f, 1.f))).Size() <= 1e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterFullThrottle, TEXT("Blechfussball.Adapter.FullThrottle"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterFullThrottle::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	if (!TestTrue(TEXT("Auto auf Boden"), PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f)))) return false;
	FBFPhysCarState Start;
	TestTrue(TEXT("Startzustand"), Phys.GetCarState(0, Start));
	Phys.SetCarInput(0, MakeInput(1.f, 0.f, 0.f, 0.f, 0.f));
	StepSeconds(Phys, 1.f);
	FBFPhysCarState End;
	TestTrue(TEXT("Endzustand"), Phys.GetCarState(0, End));
	AddInfo(FString::Printf(TEXT("Throttle 1s: X %.1f -> %.1f, Vel=(%.1f, %.1f, %.1f), |Vel|=%.1f"),
		Start.Pos.X, End.Pos.X, End.Vel.X, End.Vel.Y, End.Vel.Z, End.Vel.Size()));
	TestTrue(TEXT("Fahrt in +X (Gegenstand)"), End.Pos.X > Start.Pos.X + 100.f);
	TestTrue(TEXT("Tempo > 900 uu/s nach 1 s"), End.Vel.Size() > 900.f);
	TestTrue(TEXT("Vorwärts in +X"), End.Vel.X > 900.f);
	TestTrue(TEXT("Y bleibt nahe 0"), FMath::Abs(End.Pos.Y) < 100.f && FMath::Abs(End.Vel.Y) < 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterSteerRight, TEXT("Blechfussball.Adapter.SteerRight"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterSteerRight::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	if (!TestTrue(TEXT("Auto auf Boden"), PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f)))) return false;
	FBFPhysCarState Start;
	TestTrue(TEXT("Startzustand"), Phys.GetCarState(0, Start));
	Phys.SetCarInput(0, MakeInput(1.f, 1.f, 0.f, 0.f, 0.f)); // Steer +1
	StepSeconds(Phys, 1.f);
	FBFPhysCarState End;
	TestTrue(TEXT("Endzustand"), Phys.GetCarState(0, End));
	const float YawDeg = YawDegOf(End.Rot);
	AddInfo(FString::Printf(TEXT("Steer +1: Yaw %.2f Grad, Forward=(%.3f, %.3f, %.3f)"),
		YawDeg, End.Rot.RotateVector(FVector(1.f, 0.f, 0.f)).X,
		End.Rot.RotateVector(FVector(1.f, 0.f, 0.f)).Y,
		End.Rot.RotateVector(FVector(1.f, 0.f, 0.f)).Z));
	TestTrue(TEXT("Steer +1 dreht nach rechts (Yaw > 5 Grad)"), YawDeg > 5.f);
	TestTrue(TEXT("Forward dreht zu +Y"), End.Rot.RotateVector(FVector(1.f, 0.f, 0.f)).Y > 0.05f);
	return true;
}

// P9-Fahrtest-Feedback 7: SteerScale 1.2 erzeugt bei gleichem Input
// (Throttle 1, Steer 0.5 - ungeklemmt, damit die Skalierung wirkt)
// mehr Yaw als Scale 1.0. Global wird danach auf 1.0 zurueckgesetzt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterSteerScale, TEXT("Blechfussball.Adapter.SteerScale"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterSteerScale::RunTest(const FString& Parameters)
{
	auto MeasureYaw = [](float Scale, float& OutYaw) -> bool
	{
		SetBFSteerScale(Scale);
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!EnsureReady(Phys, Err)) return false;
		if (!PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f))) return false;
		Phys.SetCarInput(0, MakeInput(1.f, 0.5f, 0.f, 0.f, 0.f)); // Steer 0.5
		StepSeconds(Phys, 1.f);
		FBFPhysCarState End;
		if (!Phys.GetCarState(0, End)) return false;
		OutYaw = YawDegOf(End.Rot);
		return true;
	};
	float YawScale10 = 0.f, YawScale12 = 0.f;
	const bool bOk10 = MeasureYaw(1.0f, YawScale10);
	const bool bOk12 = MeasureYaw(1.2f, YawScale12);
	SetBFSteerScale(BFConfig::SteerScale); // Standard wiederherstellen
	if (!TestTrue(TEXT("SteerScale 1.0 gemessen"), bOk10)) return false;
	if (!TestTrue(TEXT("SteerScale 1.2 gemessen"), bOk12)) return false;
	AddInfo(FString::Printf(TEXT("Steer 0.5, 1 s: Yaw Scale 1.0 = %.2f Grad, Scale 1.2 = %.2f Grad"), YawScale10, YawScale12));
	TestTrue(TEXT("Beide Laeufe drehen (Yaw > 5 Grad)"), YawScale10 > 5.f && YawScale12 > 5.f);
	TestTrue(TEXT("SteerScale 1.2 > Scale 1.0 (Yaw + >1 Grad)"), YawScale12 > YawScale10 + 1.f);
	TestTrue(TEXT("Global nach Test wieder 1.0"), FMath::IsNearlyEqual(GetBFSteerScale(), 1.0f, 1e-4f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterJump, TEXT("Blechfussball.Adapter.Jump"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterJump::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	if (!TestTrue(TEXT("Auto auf Boden"), PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f)))) return false;
	FBFPhysCarState Rest;
	TestTrue(TEXT("Ruhezustand"), Phys.GetCarState(0, Rest));
	TestTrue(TEXT("Start: am Boden"), Rest.bGrounded);
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f, true)); // Jump für einen Tick
	Phys.Step(Dt120);
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f));
	float MaxZ = Rest.Pos.Z;
	bool SawAirborne = false;
	for (int32 i = 0; i < 240; ++i) // 2 s
	{
		Phys.Step(Dt120);
		FBFPhysCarState S;
		if (Phys.GetCarState(0, S))
		{
			MaxZ = FMath::Max(MaxZ, S.Pos.Z);
			if (!S.bGrounded) SawAirborne = true;
		}
	}
	AddInfo(FString::Printf(TEXT("Sprung: Ruhe z=%.3f max z=%.3f"), Rest.Pos.Z, MaxZ));
	TestTrue(TEXT("Sprung hebt deutlich ab (> Ruhe + 20)"), MaxZ > Rest.Pos.Z + 20.f);
	TestTrue(TEXT("Sprung: Boden-Kontakt geht verloren"), SawAirborne);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterAirControls, TEXT("Blechfussball.Adapter.AirControls"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterAirControls::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }

	// Pitch +1: Nase runter -> Vorwärtsvektor Z wird negativ.
	if (!TestTrue(TEXT("Pitch: in Luft"), PlaceInAir(Phys, FVector(0.f, 0.f, 400.f)))) return false;
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 1.f, 0.f, 0.f));
	StepSeconds(Phys, 0.3f);
	FBFPhysCarState PitchState;
	TestTrue(TEXT("Pitch: Zustand"), Phys.GetCarState(0, PitchState));
	const FVector PitchForward = PitchState.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
	AddInfo(FString::Printf(TEXT("Pitch +1 0.3s: Forward=(%.3f, %.3f, %.3f)"), PitchForward.X, PitchForward.Y, PitchForward.Z));
	TestTrue(TEXT("Pitch +1: Forward.Z negativ"), PitchForward.Z < -0.05f);

	// Roll +1: rechte Seite tiefer -> Rechtsvektor Z wird negativ.
	if (!TestTrue(TEXT("Roll: in Luft"), PlaceInAir(Phys, FVector(0.f, 0.f, 400.f)))) return false;
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 1.f));
	StepSeconds(Phys, 0.3f);
	FBFPhysCarState RollState;
	TestTrue(TEXT("Roll: Zustand"), Phys.GetCarState(0, RollState));
	const FVector RollRight = RollState.Rot.RotateVector(FVector(0.f, 1.f, 0.f));
	AddInfo(FString::Printf(TEXT("Roll +1 0.3s: Right=(%.3f, %.3f, %.3f)"), RollRight.X, RollRight.Y, RollRight.Z));
	TestTrue(TEXT("Roll +1: rechte Seite tiefer (Right.Z negativ)"), RollRight.Z < -0.05f);

	// Yaw +1: Gieren nach rechts -> Yaw positiv, Forward zu +Y.
	if (!TestTrue(TEXT("Yaw: in Luft"), PlaceInAir(Phys, FVector(0.f, 0.f, 400.f)))) return false;
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 1.f, 0.f));
	StepSeconds(Phys, 0.3f);
	FBFPhysCarState YawState;
	TestTrue(TEXT("Yaw: Zustand"), Phys.GetCarState(0, YawState));
	const float YawDeg = YawDegOf(YawState.Rot);
	AddInfo(FString::Printf(TEXT("Yaw +1 0.3s: Yaw=%.2f Grad"), YawDeg));
	TestTrue(TEXT("Yaw +1: Yaw positiv (> 5 Grad)"), YawDeg > 5.f);
	return true;
}

// P10e - Control-Semantik Boden/Luft: Belegung W/S wirkt am Boden nur als
// Gas/Bremse (Pitch +1 dreht am Boden nicht), Steer +1 dreht am Boden nach
// rechts; in der Luft: Pitch +1 Nase runter, Roll +1 rechte Seite tiefer,
// Yaw +1 nach rechts. (Ausfuehrlichere Luftwerte: Adapter.AirControls.)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterControlSemantics, TEXT("Blechfussball.Adapter.ControlSemantics"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterControlSemantics::RunTest(const FString& Parameters)
{
	// --- Boden: W-artig (Throttle=1, Pitch=1) faehrt vorwaerts, ohne zu nicken.
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!TestTrue(TEXT("Boden vorwaerts: Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
		if (!TestTrue(TEXT("Boden vorwaerts: auf Boden"), PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f)))) return false;
		Phys.SetCarInput(0, MakeInput(1.f, 0.f, 1.f, 0.f, 0.f)); // Gas + Pitch (W-Taste)
		float MaxTiltDeg = 0.f;
		bool bGroundedAll = true;
		for (int32 i = 0; i < 120; ++i) // 1 s
		{
			Phys.Step(Dt120);
			FBFPhysCarState S;
			if (!Phys.GetCarState(0, S)) break;
			const FVector Fwd = S.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
			MaxTiltDeg = FMath::Max(MaxTiltDeg, FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((float)FMath::Abs(Fwd.Z), 0.f, 1.f))));
			if (!S.bGrounded) bGroundedAll = false;
		}
		FBFPhysCarState End;
		TestTrue(TEXT("Boden vorwaerts: Zustand"), Phys.GetCarState(0, End));
		AddInfo(FString::Printf(TEXT("Boden W-artig 1 s: Pos=(%.1f, %.1f, %.1f) Vel.X=%.1f Neigung max=%.2f Grad grounded immer=%d"),
			End.Pos.X, End.Pos.Y, End.Pos.Z, End.Vel.X, MaxTiltDeg, bGroundedAll ? 1 : 0));
		TestTrue(TEXT("Boden W-artig: faehrt vorwaerts (> 400 uu)"), End.Pos.X > -1600.f && End.Vel.X > 300.f);
		TestTrue(TEXT("Boden W-artig: Pitch erzeugt keine Nickbewegung (Neigung < 2 Grad)"), MaxTiltDeg < 2.f);
		TestTrue(TEXT("Boden W-artig: bleibt am Boden"), End.bGrounded);
	}
	// --- Boden: S-artig (Throttle=-1, Pitch=-1) faehrt rueckwaerts, ohne zu nicken.
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!TestTrue(TEXT("Boden rueckwaerts: Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
		if (!TestTrue(TEXT("Boden rueckwaerts: auf Boden"), PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f)))) return false;
		Phys.SetCarInput(0, MakeInput(-1.f, 0.f, -1.f, 0.f, 0.f)); // Rueckwaerts + Pitch -1 (S-Taste)
		float MaxTiltDeg = 0.f;
		for (int32 i = 0; i < 120; ++i)
		{
			Phys.Step(Dt120);
			FBFPhysCarState S;
			if (!Phys.GetCarState(0, S)) break;
			const FVector Fwd = S.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
			MaxTiltDeg = FMath::Max(MaxTiltDeg, FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((float)FMath::Abs(Fwd.Z), 0.f, 1.f))));
		}
		FBFPhysCarState End;
		TestTrue(TEXT("Boden rueckwaerts: Zustand"), Phys.GetCarState(0, End));
		AddInfo(FString::Printf(TEXT("Boden S-artig 1 s: Pos=(%.1f, %.1f, %.1f) Vel.X=%.1f Neigung max=%.2f Grad"),
			End.Pos.X, End.Pos.Y, End.Pos.Z, End.Vel.X, MaxTiltDeg));
		TestTrue(TEXT("Boden S-artig: faehrt rueckwaerts (Vel.X < -100)"), End.Vel.X < -100.f && End.Pos.X < -2000.f);
		TestTrue(TEXT("Boden S-artig: Pitch -1 erzeugt keine Nickbewegung (Neigung < 2 Grad)"), MaxTiltDeg < 2.f);
	}
	// --- Boden: Steer +1 (mit Gas) dreht nach rechts (Yaw positiv).
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!TestTrue(TEXT("Boden Steer: Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
		if (!TestTrue(TEXT("Boden Steer: auf Boden"), PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f)))) return false;
		Phys.SetCarInput(0, MakeInput(1.f, 1.f, 0.f, 0.f, 0.f));
		StepSeconds(Phys, 0.6f);
		FBFPhysCarState End;
		TestTrue(TEXT("Boden Steer: Zustand"), Phys.GetCarState(0, End));
		const float YawDeg = YawDegOf(End.Rot);
		AddInfo(FString::Printf(TEXT("Boden Steer +1 0.6 s: Yaw=%.2f Grad"), YawDeg));
		TestTrue(TEXT("Boden Steer +1: Yaw positiv (> 5 Grad)"), YawDeg > 5.f);
		TestTrue(TEXT("Boden Steer +1: bleibt am Boden"), End.bGrounded);
	}
	// --- Luft: Pitch +1 Nase runter, Roll +1 rechte Seite tiefer, Yaw +1 rechts.
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!TestTrue(TEXT("Luft: Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
		if (!TestTrue(TEXT("Luft Pitch: Start"), PlaceInAir(Phys, FVector(0.f, 0.f, 400.f)))) return false;
		Phys.SetCarInput(0, MakeInput(0.f, 0.f, 1.f, 0.f, 0.f));
		StepSeconds(Phys, 0.3f);
		FBFPhysCarState S;
		TestTrue(TEXT("Luft Pitch: Zustand"), Phys.GetCarState(0, S));
		const FVector PitchFwd = S.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
		if (!TestTrue(TEXT("Luft Roll: Start"), PlaceInAir(Phys, FVector(0.f, 0.f, 400.f)))) return false;
		Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 1.f));
		StepSeconds(Phys, 0.3f);
		TestTrue(TEXT("Luft Roll: Zustand"), Phys.GetCarState(0, S));
		const FVector RollRight = S.Rot.RotateVector(FVector(0.f, 1.f, 0.f));
		if (!TestTrue(TEXT("Luft Yaw: Start"), PlaceInAir(Phys, FVector(0.f, 0.f, 400.f)))) return false;
		Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 1.f, 0.f));
		StepSeconds(Phys, 0.3f);
		TestTrue(TEXT("Luft Yaw: Zustand"), Phys.GetCarState(0, S));
		const float AirYawDeg = YawDegOf(S.Rot);
		AddInfo(FString::Printf(TEXT("Luft 0.3 s: Pitch +1 Forward.Z=%.3f, Roll +1 Right.Z=%.3f, Yaw +1 Yaw=%.2f Grad"),
			PitchFwd.Z, RollRight.Z, AirYawDeg));
		TestTrue(TEXT("Luft Pitch +1: Forward.Z negativ (Nase runter)"), PitchFwd.Z < -0.05f);
		TestTrue(TEXT("Luft Roll +1: Right.Z negativ (rechte Seite tiefer)"), RollRight.Z < -0.05f);
		TestTrue(TEXT("Luft Yaw +1: Yaw positiv (> 5 Grad)"), AirYawDeg > 5.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterGoalEvent, TEXT("Blechfussball.Adapter.GoalEvent"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterGoalEvent::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	// Auto weit weg parken, damit es den Ball nicht berührt.
	if (!TestTrue(TEXT("Auto parken"), PlaceOnGround(Phys, FVector(-3000.f, 0.f, 17.f)))) return false;

	FBFPhysBallState Ball;
	Ball.Pos = FVector(4000.f, 0.f, 93.f); Ball.Rot = FQuat::Identity;
	Ball.Vel = FVector(4000.f, 0.f, 0.f); Ball.AngVel = FVector::ZeroVector;
	TestTrue(TEXT("Ball setzen"), Phys.SetBallState(Ball));
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f));
	Phys.ConsumeEvents(); // evtl. Altlasten leeren
	bool bGoal = false;
	int32 GoalTeam = -1;
	float MaxBallX = Ball.Pos.X;
	for (int32 i = 0; i < 120 && !bGoal; ++i) // max. 1 s
	{
		Phys.Step(Dt120);
		FBFPhysBallState Now;
		if (Phys.GetBallState(Now)) MaxBallX = FMath::Max(MaxBallX, Now.Pos.X);
		for (const FBFPhysEvent& Ev : Phys.ConsumeEvents())
		{
			if (Ev.Type == EBFPhysEventType::Goal) { bGoal = true; GoalTeam = Ev.Team; }
		}
	}
	AddInfo(FString::Printf(TEXT("Ball: max X=%.1f (Torlinie 5124.25), Goal=%d Team=%d"), MaxBallX, bGoal ? 1 : 0, GoalTeam));
	TestTrue(TEXT("Ball überschreitet Torlinie (> 5124.25) oder Tor-Event"), bGoal || MaxBallX > 5124.25f);
	TestTrue(TEXT("Tor-Event vorhanden"), bGoal);
	TestTrue(TEXT("Tor für Team 0 (Blau, +X-Tor)"), GoalTeam == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterStateRoundtrip, TEXT("Blechfussball.Adapter.StateRoundtrip"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterStateRoundtrip::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	TestTrue(TEXT("Zweites Auto (Team 1, Slot 1)"), Phys.AddCar(1, 1));
	TestTrue(TEXT("Doppel-Slot abgelehnt"), !Phys.AddCar(0, 0));

	FBFPhysCarState Car;
	Car.Slot = 0; Car.Team = 0; Car.Pos = FVector(-1500.f, 800.f, 25.f);
	Car.Rot = FQuat(FRotator(10.f, -25.f, 5.f));
	Car.Vel = FVector(-200.f, 300.f, 50.f); Car.AngVel = FVector(0.2f, -0.3f, 0.1f); Car.Boost = 77.f;
	TestTrue(TEXT("SetCarState"), Phys.SetCarState(0, Car));
	FBFPhysCarState Back;
	TestTrue(TEXT("GetCarState"), Phys.GetCarState(0, Back));
	TestTrue(TEXT("Car Pos +-0.1"), (Back.Pos - Car.Pos).Size() <= 0.1f);
	TestTrue(TEXT("Car Vel +-0.1"), (Back.Vel - Car.Vel).Size() <= 0.1f);
	TestTrue(TEXT("Car AngVel +-0.1"), (Back.AngVel - Car.AngVel).Size() <= 0.1f);
	TestTrue(TEXT("Car Boost +-0.1"), FMath::Abs(Back.Boost - Car.Boost) <= 0.1f);
	TestTrue(TEXT("Car Basis X"), (Back.Rot.RotateVector(FVector(1.f, 0.f, 0.f)) - Car.Rot.RotateVector(FVector(1.f, 0.f, 0.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Car Basis Y"), (Back.Rot.RotateVector(FVector(0.f, 1.f, 0.f)) - Car.Rot.RotateVector(FVector(0.f, 1.f, 0.f))).Size() <= 1e-3f);
	TestTrue(TEXT("Car Basis Z"), (Back.Rot.RotateVector(FVector(0.f, 0.f, 1.f)) - Car.Rot.RotateVector(FVector(0.f, 0.f, 1.f))).Size() <= 1e-3f);

	FBFPhysBallState Ball;
	Ball.Pos = FVector(500.f, -600.f, 120.f); Ball.Rot = FQuat::Identity;
	Ball.Vel = FVector(100.f, -100.f, 20.f); Ball.AngVel = FVector(0.1f, 0.2f, 0.3f);
	TestTrue(TEXT("SetBallState"), Phys.SetBallState(Ball));
	FBFPhysBallState BallBack;
	TestTrue(TEXT("GetBallState"), Phys.GetBallState(BallBack));
	TestTrue(TEXT("Ball Pos +-0.1"), (BallBack.Pos - Ball.Pos).Size() <= 0.1f);
	TestTrue(TEXT("Ball Vel +-0.1"), (BallBack.Vel - Ball.Vel).Size() <= 0.1f);

	TArray<FBFPhysPadState> Pads;
	TestTrue(TEXT("GetPads"), Phys.GetPads(Pads));
	TestTrue(TEXT("Pads vorhanden"), Pads.Num() > 0);

	TestTrue(TEXT("RemoveCar Slot 1"), Phys.RemoveCar(1));
	TestTrue(TEXT("GetCarState nach Remove -> false"), !Phys.GetCarState(1, Back));
	TestTrue(TEXT("RemoveCar Slot 0"), Phys.RemoveCar(0));
	TestTrue(TEXT("GetCarState Slot 0 nach Remove -> false"), !Phys.GetCarState(0, Back));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterBackendSwitch, TEXT("Blechfussball.Adapter.BackendSwitch"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterBackendSwitch::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("-physics=rocketsim -> RocketSim"), BFPhysicsBackendFromCommandLine(TEXT("-physics=rocketsim")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("physics=rocketsim ohne Minus -> RocketSim"), BFPhysicsBackendFromCommandLine(TEXT("physics=rocketsim")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("-autotrain -physics=ROCKETSIM -> RocketSim"), BFPhysicsBackendFromCommandLine(TEXT("-autotrain -physics=ROCKETSIM -nullrhi")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("-physics=legacy -> Legacy"), BFPhysicsBackendFromCommandLine(TEXT("-physics=legacy")), EBFPhysBackend::Legacy);
	TestEqual(TEXT("-physics=LEGACY (case-insensitiv) -> Legacy"), BFPhysicsBackendFromCommandLine(TEXT("-physics=LEGACY")), EBFPhysBackend::Legacy);
	TestEqual(TEXT("ohne Schalter -> RocketSim (Standard)"), BFPhysicsBackendFromCommandLine(TEXT("-autotrain -nullrhi")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("leere Zeile -> RocketSim (Standard)"), BFPhysicsBackendFromCommandLine(TEXT("")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("unbekannter Wert -> RocketSim (Standard)"), BFPhysicsBackendFromCommandLine(TEXT("-physics=wasauchimmer")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("FromValue rocketsim"), BFPhysicsBackendFromValue(TEXT("rocketsim")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("FromValue ROCKETSIM (case-insensitiv)"), BFPhysicsBackendFromValue(TEXT("ROCKETSIM")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("FromValue legacy"), BFPhysicsBackendFromValue(TEXT("legacy")), EBFPhysBackend::Legacy);
	TestEqual(TEXT("FromValue Legacy (case-insensitiv)"), BFPhysicsBackendFromValue(TEXT("Legacy")), EBFPhysBackend::Legacy);
	TestEqual(TEXT("FromValue unbekannt -> RocketSim"), BFPhysicsBackendFromValue(TEXT("wasauchimmer")), EBFPhysBackend::RocketSim);
	TestEqual(TEXT("FromValue leer -> RocketSim"), BFPhysicsBackendFromValue(TEXT("")), EBFPhysBackend::RocketSim);
	// P9-Testknopf Ballmasse: Parser -bf.BallMassScale= (geklemmt 0.5..3.0).
	TestTrue(TEXT("-bf.BallMassScale=1.4 -> 1.4"), FMath::IsNearlyEqual(BFParseBallMassScaleFromCommandLine(TEXT("-autobot -bf.BallMassScale=1.4 -physics=rocketsim")), 1.4f, 1e-4f));
	TestTrue(TEXT("-bf.BallMassScale=1.5 (URL-Fragment) -> 1.5"), FMath::IsNearlyEqual(BFParseBallMassScaleFromCommandLine(TEXT("-physics=rocketsim -bf .BallMassScale=1.5")), 1.5f, 1e-4f));
	TestTrue(TEXT("-bf.BallMassScale=10 -> geklemmt 3.0"), FMath::IsNearlyEqual(BFParseBallMassScaleFromCommandLine(TEXT("-bf.BallMassScale=10")), 3.0f, 1e-4f));
	TestTrue(TEXT("-bf.BallMassScale=0.1 -> geklemmt 0.5"), FMath::IsNearlyEqual(BFParseBallMassScaleFromCommandLine(TEXT("-bf.BallMassScale=0.1")), 0.5f, 1e-4f));
	TestTrue(TEXT("-bf.BallMassScale=abc -> Standard 1.0"), FMath::IsNearlyEqual(BFParseBallMassScaleFromCommandLine(TEXT("-bf.BallMassScale=abc")), 1.0f, 1e-4f));
	TestTrue(TEXT("ohne BallMassScale -> 1.0"), FMath::IsNearlyEqual(BFParseBallMassScaleFromCommandLine(TEXT("-autotrain -physics=rocketsim")), 1.0f, 1e-4f));
	TestTrue(TEXT("Standard ist BFConfig::BallMassScale = 1.0 (RL-Referenz)"), FMath::IsNearlyEqual(BFConfig::BallMassScale, 1.0f, 1e-4f));
	SetBFBallMassScale(1.5f);
	TestTrue(TEXT("Getter nach Set 1.5"), FMath::IsNearlyEqual(GetBFBallMassScale(), 1.5f, 1e-4f));
	SetBFBallMassScale(BFConfig::BallMassScale); // Standard wiederherstellen
	// P9-Testknopf Lenkung: Parser -bf.SteerScale= (geklemmt 0.5..2.0).
	TestTrue(TEXT("-bf.SteerScale=1.2 -> 1.2"), FMath::IsNearlyEqual(BFParseSteerScaleFromCommandLine(TEXT("-autobot -bf.SteerScale=1.2 -physics=rocketsim")), 1.2f, 1e-4f));
	TestTrue(TEXT("-bf.SteerScale=1.2 (URL-Fragment) -> 1.2"), FMath::IsNearlyEqual(BFParseSteerScaleFromCommandLine(TEXT("-physics=rocketsim -bf .SteerScale=1.2")), 1.2f, 1e-4f));
	TestTrue(TEXT("-bf.SteerScale=10 -> geklemmt 2.0"), FMath::IsNearlyEqual(BFParseSteerScaleFromCommandLine(TEXT("-bf.SteerScale=10")), 2.0f, 1e-4f));
	TestTrue(TEXT("-bf.SteerScale=0.1 -> geklemmt 0.5"), FMath::IsNearlyEqual(BFParseSteerScaleFromCommandLine(TEXT("-bf.SteerScale=0.1")), 0.5f, 1e-4f));
	TestTrue(TEXT("-bf.SteerScale=abc -> Standard 1.0"), FMath::IsNearlyEqual(BFParseSteerScaleFromCommandLine(TEXT("-bf.SteerScale=abc")), 1.0f, 1e-4f));
	TestTrue(TEXT("ohne SteerScale -> 1.0"), FMath::IsNearlyEqual(BFParseSteerScaleFromCommandLine(TEXT("-autotrain -physics=rocketsim")), 1.0f, 1e-4f));
	TestTrue(TEXT("Standard ist BFConfig::SteerScale = 1.0 (RL-Referenz)"), FMath::IsNearlyEqual(BFConfig::SteerScale, 1.0f, 1e-4f));
	TestTrue(TEXT("BFClampSteerScale(NaN) -> Standard 1.0"), FMath::IsNearlyEqual(BFClampSteerScale(NAN), 1.0f, 1e-4f));
	SetBFSteerScale(1.2f);
	TestTrue(TEXT("Getter nach Set 1.2"), FMath::IsNearlyEqual(GetBFSteerScale(), 1.2f, 1e-4f));
	SetBFSteerScale(10.f);
	TestTrue(TEXT("Setter klemmt 10 -> 2.0"), FMath::IsNearlyEqual(GetBFSteerScale(), 2.0f, 1e-4f));
	SetBFSteerScale(BFConfig::SteerScale); // Standard wiederherstellen
	// Getter/Setter zentral: Startwert RocketSim (P10a), dann setzen und zurück.
	SetBFPhysicsBackend(EBFPhysBackend::RocketSim);
	TestEqual(TEXT("Getter Standard RocketSim"), GetBFPhysicsBackend(), EBFPhysBackend::RocketSim);
	SetBFPhysicsBackend(EBFPhysBackend::Legacy);
	TestEqual(TEXT("Getter nach Set Legacy"), GetBFPhysicsBackend(), EBFPhysBackend::Legacy);
	SetBFPhysicsBackend(EBFPhysBackend::RocketSim); // Standard wiederherstellen
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterRemoveCarMiddle, TEXT("Blechfussball.Adapter.RemoveCarMiddle"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterRemoveCarMiddle::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init"), Phys.Init(Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	TestTrue(TEXT("Auto Slot 0"), Phys.AddCar(0, 0));
	TestTrue(TEXT("Auto Slot 1"), Phys.AddCar(0, 1));
	TestTrue(TEXT("Auto Slot 2"), Phys.AddCar(1, 2));
	FBFPhysCarState Distinct;
	Distinct.Slot = 2; Distinct.Team = 1; Distinct.Pos = FVector(1111.f, -222.f, 25.f);
	Distinct.Rot = FQuat::Identity; Distinct.Vel = FVector::ZeroVector; Distinct.AngVel = FVector::ZeroVector; Distinct.Boost = 55.f;
	TestTrue(TEXT("Slot 2 setzen"), Phys.SetCarState(2, Distinct));
	TestTrue(TEXT("Mittleres Slot 1 entfernen"), Phys.RemoveCar(1));
	FBFPhysCarState Back;
	TestTrue(TEXT("Slot 2 nach Indexverschiebung lesbar"), Phys.GetCarState(2, Back));
	TestTrue(TEXT("Slot 2 Position erhalten"), (Back.Pos - Distinct.Pos).Size() <= 0.1f);
	TestTrue(TEXT("Slot 2 Boost erhalten"), FMath::Abs(Back.Boost - 55.f) <= 0.1f);
	TestTrue(TEXT("Slot 1 weg"), !Phys.GetCarState(1, Back));
	TestTrue(TEXT("Slot 0 lesbar"), Phys.GetCarState(0, Back));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterAirControlsRotated, TEXT("Blechfussball.Adapter.AirControlsRotated"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterAirControlsRotated::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	// Luftsteuerung aus gedrehter Lage: 45 Grad Yaw, dann Pitch +1 (Nase runter).
	FBFPhysCarState S;
	S.Slot = 0; S.Team = 0; S.Pos = FVector(0.f, 0.f, 500.f);
	S.Rot = FQuat(FRotator(0.f, 45.f, 0.f));
	S.Vel = FVector::ZeroVector; S.AngVel = FVector::ZeroVector; S.Boost = 33.f;
	TestTrue(TEXT("Gedreht in Luft"), Phys.SetCarState(0, S));
	Phys.SetCarInput(0, MakeInput(0.f, 0.f, 1.f, 0.f, 0.f));
	StepSeconds(Phys, 0.3f);
	FBFPhysCarState After;
	TestTrue(TEXT("Zustand"), Phys.GetCarState(0, After));
	const FVector Fwd = After.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
	AddInfo(FString::Printf(TEXT("Pitch +1 aus 45 Grad: Forward=(%.3f, %.3f, %.3f)"), Fwd.X, Fwd.Y, Fwd.Z));
	TestTrue(TEXT("Pitch +1: Forward.Z negativ (Nase runter)"), Fwd.Z < -0.05f);
	TestTrue(TEXT("Gedreht: Forward.X/Y noch positiv"), Fwd.X > 0.3f && Fwd.Y > 0.3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterSanitize, TEXT("Blechfussball.Adapter.StateSanitize"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterSanitize::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), EnsureReady(Phys, Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	FBFPhysCarState S;
	S.Slot = 0; S.Team = 0; S.Pos = FVector(NAN, 100.f, 25.f); S.Rot = FQuat::Identity;
	S.Vel = FVector(0.f, NAN, 0.f); S.AngVel = FVector::ZeroVector; S.Boost = 250.f;
	TestTrue(TEXT("SetCarState mit NaN/Boost>100"), Phys.SetCarState(0, S));
	FBFPhysCarState Back;
	TestTrue(TEXT("GetCarState"), Phys.GetCarState(0, Back));
	TestTrue(TEXT("NaN-Position -> 0"), FMath::Abs(Back.Pos.X) <= 0.1f);
	TestTrue(TEXT("NaN-Geschwindigkeit -> 0"), FMath::Abs(Back.Vel.Y) <= 0.1f);
	TestTrue(TEXT("Boost geklemmt auf 100"), FMath::Abs(Back.Boost - 100.f) <= 0.1f);
	FBFPhysBallState B;
	B.Pos = FVector(0.f, 0.f, 93.f); B.Rot = FQuat::Identity; B.Vel = FVector(NAN, 0.f, 0.f); B.AngVel = FVector::ZeroVector;
	TestTrue(TEXT("SetBallState mit NaN"), Phys.SetBallState(B));
	FBFPhysBallState BB;
	TestTrue(TEXT("GetBallState"), Phys.GetBallState(BB));
	TestTrue(TEXT("Ball NaN-Geschwindigkeit -> 0"), FMath::Abs(BB.Vel.X) <= 0.1f);
	return true;
}

// P10b: Effektive MutatorConfig nach Init gegen RocketSim-Quellwerte
// (RLConst: GRAVITY_Z=-650, BALL_MASS_BT=30, BALL_COLLISION_RADIUS_SOCCAR=
// 91.25, BALL_DRAG=0.03, BALL_MAX_SPEED=6000,
// SOCCAR_GOAL_SCORE_BASE_THRESHOLD_Y=5124.25; P13: BFConfig::GoalBaseThresholdY
// ist wieder 5124.25 (Originalmass), wird aber weiter explizit gesetzt). Toleranz 1e-4.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterEffectiveRocketSimConfig, TEXT("Blechfussball.Adapter.EffectiveRocketSimConfig"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterEffectiveRocketSimConfig::RunTest(const FString& Parameters)
{
	SetBFBallMassScale(BFConfig::BallMassScale); // Default sicherstellen
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init"), Phys.Init(Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	BFRS::FBFRSMutatorConfig Eff;
	if (!TestTrue(TEXT("GetEffectiveMutatorConfig"), Phys.GetEffectiveMutatorConfig(Eff))) return false;
	TestTrue(TEXT("Gravity.X = 0"), FMath::Abs(Eff.Gravity.X) <= 1e-4f);
	TestTrue(TEXT("Gravity.Y = 0"), FMath::Abs(Eff.Gravity.Y) <= 1e-4f);
	TestTrue(TEXT("Gravity.Z = -650"), FMath::IsNearlyEqual(Eff.Gravity.Z, -650.f, 1e-4f));
	TestTrue(TEXT("BallMass = 30 (RLConst::BALL_MASS_BT)"), FMath::IsNearlyEqual(Eff.BallMass, 30.f, 1e-4f));
	TestTrue(TEXT("BallRadius = 91.25"), FMath::IsNearlyEqual(Eff.BallRadius, 91.25f, 1e-4f));
	TestTrue(TEXT("BallDrag = 0.03"), FMath::IsNearlyEqual(Eff.BallDrag, 0.03f, 1e-4f));
	TestTrue(TEXT("BallMaxSpeed = 6000"), FMath::IsNearlyEqual(Eff.BallMaxSpeed, 6000.f, 1e-4f));
	TestTrue(TEXT("GoalBaseThresholdY = 5124.25 (P13)"), FMath::IsNearlyEqual(Eff.GoalBaseThresholdY, 5124.25f, 1e-4f));
	TestTrue(TEXT("CarMass = 180"), FMath::IsNearlyEqual(Eff.CarMass, 180.f, 1e-4f));
	return true;
}

// P10b: BallMassOverride - Default 30, Testknopf 1.5 -> 45 (neue Arena).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterBallMassOverride, TEXT("Blechfussball.Adapter.BallMassOverride"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterBallMassOverride::RunTest(const FString& Parameters)
{
	SetBFBallMassScale(BFConfig::BallMassScale);
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!TestTrue(TEXT("Init (Default)"), Phys.Init(Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); SetBFBallMassScale(BFConfig::BallMassScale); return false; }
		BFRS::FBFRSMutatorConfig Eff;
		if (!TestTrue(TEXT("Effektive Config (Default)"), Phys.GetEffectiveMutatorConfig(Eff))) { SetBFBallMassScale(BFConfig::BallMassScale); return false; }
		TestTrue(TEXT("Default: BallMass = 30"), FMath::IsNearlyEqual(Eff.BallMass, 30.f, 1e-4f));
	}
	SetBFBallMassScale(1.5f);
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!TestTrue(TEXT("Init (Scale 1.5)"), Phys.Init(Err))) { AddInfo(TEXT("Init-Fehler: ") + Err); SetBFBallMassScale(BFConfig::BallMassScale); return false; }
		BFRS::FBFRSMutatorConfig Eff;
		if (!TestTrue(TEXT("Effektive Config (Scale 1.5)"), Phys.GetEffectiveMutatorConfig(Eff))) { SetBFBallMassScale(BFConfig::BallMassScale); return false; }
		TestTrue(TEXT("Scale 1.5: BallMass = 45"), FMath::IsNearlyEqual(Eff.BallMass, 45.f, 1e-4f));
	}
	SetBFBallMassScale(BFConfig::BallMassScale); // Standard wiederherstellen
	return true;
}

// P11-5: Schwerkraft-Schalter -bf.GravityScale=<0.8..1.5> (Standard
// 1.0 = RL-Referenz). Parser/Klemmung, effektive MutatorConfig und
// Messungen ueber den Adapter bei 120 Hz: Sprung kurz/lang (Hold
// 3 bzw. 24 Ticks wie p11/rocketsim_messung_auto.cpp), Tempo nach
// 1 s Vollgas (1.0 vs. 1.15 unveraendert), Boostflug und Ballfall
// (nur Protokoll). Globale Skalierungen werden am Ende auf 1.0
// zurueckgesetzt, damit Folge-Tests die RL-Referenz sehen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterGravityScale, TEXT("Blechfussball.Adapter.GravityScale"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterGravityScale::RunTest(const FString& Parameters)
{
	// --- Parser / Klemmung / Setter ---
	TestTrue(TEXT("-bf.GravityScale=1.15 -> 1.15"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("-autobot -bf.GravityScale=1.15 -physics=rocketsim")), 1.15f, 1e-4f));
	TestTrue(TEXT("-bf.GravityScale=1.15 (URL-Fragment) -> 1.15"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("-physics=rocketsim -bf .GravityScale=1.15")), 1.15f, 1e-4f));
	TestTrue(TEXT("nacktes GravityScale=1.15 -> 1.15"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("GravityScale=1.15")), 1.15f, 1e-4f));
	TestTrue(TEXT("-bf.GravityScale=0.79 -> geklemmt 0.8"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("-bf.GravityScale=0.79")), 0.8f, 1e-4f));
	TestTrue(TEXT("-bf.GravityScale=2.0 -> geklemmt 1.5"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("-bf.GravityScale=2.0")), 1.5f, 1e-4f));
	TestTrue(TEXT("-bf.GravityScale=abc -> Standard 1.0"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("-bf.GravityScale=abc")), 1.0f, 1e-4f));
	TestTrue(TEXT("ohne GravityScale -> 1.0"), FMath::IsNearlyEqual(BFParseGravityScaleFromCommandLine(TEXT("-autotrain -physics=rocketsim")), 1.0f, 1e-4f));
	TestTrue(TEXT("Standard ist BFConfig::GravityScale = 1.0 (RL-Referenz)"), FMath::IsNearlyEqual(BFConfig::GravityScale, 1.0f, 1e-4f));
	TestTrue(TEXT("BFClampGravityScale(NaN) -> Standard 1.0"), FMath::IsNearlyEqual(BFClampGravityScale(NAN), 1.0f, 1e-4f));
	SetBFGravityScale(10.f);
	TestTrue(TEXT("Setter klemmt 10 -> 1.5"), FMath::IsNearlyEqual(GetBFGravityScale(), 1.5f, 1e-4f));
	SetBFGravityScale(NAN);
	TestTrue(TEXT("Setter NaN -> 1.0"), FMath::IsNearlyEqual(GetBFGravityScale(), 1.0f, 1e-4f));
	SetBFGravityScale(1.15f);
	TestTrue(TEXT("Getter nach Set 1.15"), FMath::IsNearlyEqual(GetBFGravityScale(), 1.15f, 1e-4f));
	BFRS::SetGravityScale(2.0f);
	TestTrue(TEXT("BFRS-Setter klemmt 2.0 -> 1.5"), FMath::IsNearlyEqual(BFRS::GetGravityScale(), 1.5f, 1e-4f));
	BFRS::SetGravityScale(1.0f);
	SetBFGravityScale(BFConfig::GravityScale); // Standard wiederherstellen

	auto MeasureConfig = [](float Scale, BFRS::FBFRSMutatorConfig& Out) -> bool
	{
		SetBFBallMassScale(BFConfig::BallMassScale);
		SetBFGravityScale(Scale);
		FBFPhysicsRocketSim Phys;
		FString Err;
		return Phys.Init(Err) && Phys.GetEffectiveMutatorConfig(Out);
	};

	auto MeasureJump = [](float Scale, int32 HoldTicks, float& OutMaxDelta) -> bool
	{
		SetBFBallMassScale(BFConfig::BallMassScale);
		SetBFGravityScale(Scale);
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!EnsureReady(Phys, Err)) return false;
		if (!PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f))) return false;
		FBFPhysCarState Rest;
		if (!Phys.GetCarState(0, Rest)) return false;
		Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f, true)); // Jump halten
		float MaxZ = Rest.Pos.Z;
		for (int32 i = 0; i < 360; ++i) // 3 s bei 120 Hz
		{
			if (i == HoldTicks) Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f)); // Jump loslassen
			Phys.Step(Dt120);
			FBFPhysCarState S;
			if (!Phys.GetCarState(0, S)) return false;
			MaxZ = FMath::Max(MaxZ, S.Pos.Z);
		}
		OutMaxDelta = MaxZ - Rest.Pos.Z;
		return true;
	};

	auto MeasureSpeed = [](float Scale, float& OutSpeed) -> bool
	{
		SetBFBallMassScale(BFConfig::BallMassScale);
		SetBFGravityScale(Scale);
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!EnsureReady(Phys, Err)) return false;
		if (!PlaceOnGround(Phys, FVector(-2000.f, 0.f, 17.f))) return false;
		Phys.SetCarInput(0, MakeInput(1.f, 0.f, 0.f, 0.f, 0.f)); // Vollgas
		StepSeconds(Phys, 1.f);
		FBFPhysCarState End;
		if (!Phys.GetCarState(0, End)) return false;
		OutSpeed = End.Vel.Size();
		return true;
	};

	auto MeasureBallFall = [](float Scale, float& OutSeconds) -> bool
	{
		SetBFBallMassScale(BFConfig::BallMassScale);
		SetBFGravityScale(Scale);
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (!EnsureReady(Phys, Err)) return false;
		FBFPhysBallState Ball;
		Ball.Pos = FVector(0.f, 0.f, 1000.f);
		Ball.Rot = FQuat::Identity;
		Ball.Vel = FVector::ZeroVector;
		Ball.AngVel = FVector::ZeroVector;
		if (!Phys.SetBallState(Ball)) return false;
		for (int32 Ticks = 1; Ticks <= 480; ++Ticks) // bis 4 s
		{
			Phys.Step(Dt120);
			FBFPhysBallState Now;
			if (!Phys.GetBallState(Now)) return false;
			if (Now.Pos.Z <= 100.f) { OutSeconds = Ticks * Dt120; return true; } // 900 uu Fallstrecke
		}
		return false;
	};

	// --- Messungen (Globale danach sofort zurueckgesetzt) ---
	BFRS::FBFRSMutatorConfig EffDefault, Eff115;
	const bool bCfgDefault = MeasureConfig(1.0f, EffDefault);
	const bool bCfg115 = MeasureConfig(1.15f, Eff115);
	float Jump10Short = 0.f, Jump10Long = 0.f, Jump115Short = 0.f, Jump115Long = 0.f;
	const bool bJump10Short = MeasureJump(1.0f, 3, Jump10Short);
	const bool bJump10Long = MeasureJump(1.0f, 24, Jump10Long);
	const bool bJump115Short = MeasureJump(1.15f, 3, Jump115Short);
	const bool bJump115Long = MeasureJump(1.15f, 24, Jump115Long);
	float Speed10 = 0.f, Speed115 = 0.f;
	const bool bSpeed10 = MeasureSpeed(1.0f, Speed10);
	const bool bSpeed115 = MeasureSpeed(1.15f, Speed115);
	float Fall10 = 0.f, Fall115 = 0.f;
	const bool bFall10 = MeasureBallFall(1.0f, Fall10);
	const bool bFall115 = MeasureBallFall(1.15f, Fall115);

	// Boostflug bei 1.15: nur Protokoll (max. Hoehe / Steigung nach 0.5 s).
	// Nase hoch (Pitch -1; +1 waere Nase runter), sonst faellt das Auto.
	SetBFBallMassScale(BFConfig::BallMassScale);
	SetBFGravityScale(1.15f);
	float BoostMaxZ = 0.f;
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (EnsureReady(Phys, Err))
		{
			FBFPhysCarState S;
			S.Slot = 0; S.Team = 0; S.Pos = FVector(0.f, 0.f, 400.f);
			// Nase 45 Grad nach oben (Rotation um +Y, negativ hebt +X an),
			// damit Boost sofort eine Aufwaertskomponente hat.
			S.Rot = FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-45.f));
			S.Vel = FVector::ZeroVector; S.AngVel = FVector::ZeroVector; S.Boost = 100.f;
			if (Phys.SetCarState(0, S))
			{
				Phys.SetCarInput(0, MakeInput(1.f, 0.f, -1.f, 0.f, 0.f, false, true));
				BoostMaxZ = 400.f;
				FBFPhysCarState End;
				for (int32 i = 0; i < 60; ++i) // 0.5 s bei 120 Hz
				{
					Phys.Step(Dt120);
					FBFPhysCarState Now;
					if (Phys.GetCarState(0, Now)) { BoostMaxZ = FMath::Max(BoostMaxZ, Now.Pos.Z); End = Now; }
				}
				AddInfo(FString::Printf(TEXT("Boostflug-Endzustand: Pos=(%.1f, %.1f, %.1f) Vel=(%.1f, %.1f, %.1f) Forward.Z=%.3f"),
					End.Pos.X, End.Pos.Y, End.Pos.Z, End.Vel.X, End.Vel.Y, End.Vel.Z, End.Rot.RotateVector(FVector(1.f, 0.f, 0.f)).Z));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Boostflug 1.15: Start z=400, max z=%.1f (Steigung %.1f uu)"), BoostMaxZ, BoostMaxZ - 400.f));

	SetBFGravityScale(BFConfig::GravityScale);
	SetBFBallMassScale(BFConfig::BallMassScale);
	BFRS::SetGravityScale(1.0f);
	BFRS::SetBallMassScale(1.0f);

	// --- Auswertung ---
	TestTrue(TEXT("Effektive Config (Default) gemessen"), bCfgDefault);
	TestTrue(TEXT("Effektive Config (1.15) gemessen"), bCfg115);
	TestTrue(TEXT("Default: Gravity.Z = -650 +- 0.1"), FMath::IsNearlyEqual(EffDefault.Gravity.Z, -650.f, 0.1f));
	TestTrue(TEXT("Default: Gravity.X/Y = 0"), FMath::Abs(EffDefault.Gravity.X) <= 1e-4f && FMath::Abs(EffDefault.Gravity.Y) <= 1e-4f);
	TestTrue(TEXT("1.15: Gravity.Z = -747.5 +- 0.1"), FMath::IsNearlyEqual(Eff115.Gravity.Z, -747.5f, 0.1f));
	TestTrue(TEXT("1.15: BallRadius unveraendert"), FMath::IsNearlyEqual(Eff115.BallRadius, EffDefault.BallRadius, 1e-4f));
	TestTrue(TEXT("1.15: BallMass unveraendert"), FMath::IsNearlyEqual(Eff115.BallMass, EffDefault.BallMass, 1e-4f));
	TestTrue(TEXT("1.15: BallDrag unveraendert"), FMath::IsNearlyEqual(Eff115.BallDrag, EffDefault.BallDrag, 1e-4f));
	TestTrue(TEXT("1.15: BallWorldRestitution unveraendert"), FMath::IsNearlyEqual(Eff115.BallWorldRestitution, EffDefault.BallWorldRestitution, 1e-4f));
	TestTrue(TEXT("1.15: CarMass unveraendert"), FMath::IsNearlyEqual(Eff115.CarMass, EffDefault.CarMass, 1e-4f));
	AddInfo(FString::Printf(TEXT("Config Default: Gravity.Z=%.3f BallMass=%.4f BallRadius=%.4f BallDrag=%.4f Restitution=%.4f CarMass=%.1f"),
		EffDefault.Gravity.Z, EffDefault.BallMass, EffDefault.BallRadius, EffDefault.BallDrag, EffDefault.BallWorldRestitution, EffDefault.CarMass));
	AddInfo(FString::Printf(TEXT("Config 1.15:    Gravity.Z=%.3f BallMass=%.4f BallRadius=%.4f BallDrag=%.4f Restitution=%.4f CarMass=%.1f"),
		Eff115.Gravity.Z, Eff115.BallMass, Eff115.BallRadius, Eff115.BallDrag, Eff115.BallWorldRestitution, Eff115.CarMass));

	TestTrue(TEXT("Sprung 1.0 kurz gemessen"), bJump10Short);
	TestTrue(TEXT("Sprung 1.0 lang gemessen"), bJump10Long);
	TestTrue(TEXT("Sprung 1.15 kurz gemessen"), bJump115Short);
	TestTrue(TEXT("Sprung 1.15 lang gemessen"), bJump115Long);
	AddInfo(FString::Printf(TEXT("Sprung kurz: 1.0 = %.1f uu, 1.15 = %.1f uu (Soll 63 +- 2)"), Jump10Short, Jump115Short));
	AddInfo(FString::Printf(TEXT("Sprung lang: 1.0 = %.1f uu, 1.15 = %.1f uu (Soll 183 +- 4)"), Jump10Long, Jump115Long));
	TestTrue(TEXT("Sprung 1.0 kurz 72 +- 3 uu"), FMath::Abs(Jump10Short - 72.f) <= 3.f);
	TestTrue(TEXT("Sprung 1.0 lang 215 +- 5 uu"), FMath::Abs(Jump10Long - 215.f) <= 5.f);
	TestTrue(TEXT("Sprung 1.15 kurz 63 +- 2 uu"), FMath::Abs(Jump115Short - 63.f) <= 2.f);
	TestTrue(TEXT("Sprung 1.15 lang 183 +- 4 uu"), FMath::Abs(Jump115Long - 183.f) <= 4.f);

	TestTrue(TEXT("Tempo 1.0 gemessen"), bSpeed10);
	TestTrue(TEXT("Tempo 1.15 gemessen"), bSpeed115);
	AddInfo(FString::Printf(TEXT("Vollgas 1 s: 1.0 = %.1f uu/s, 1.15 = %.1f uu/s"), Speed10, Speed115));
	TestTrue(TEXT("Tempo nach 1 s Vollgas 1.0 vs 1.15 +- 1 %"), Speed10 > 0.f && FMath::Abs(Speed115 - Speed10) / Speed10 <= 0.01f);

	TestTrue(TEXT("Ballfall 1.0 gemessen"), bFall10);
	TestTrue(TEXT("Ballfall 1.15 gemessen"), bFall115);
	AddInfo(FString::Printf(TEXT("Ballfall ab 1000 uu (bis z<=100): 1.0 = %.3f s, 1.15 = %.3f s"), Fall10, Fall115));
	TestTrue(TEXT("Ballfall 1.0 = 1.67 +- 0.05 s"), FMath::Abs(Fall10 - 1.67f) <= 0.05f);
	TestTrue(TEXT("Ballfall 1.15 = 1.56 +- 0.05 s"), FMath::Abs(Fall115 - 1.56f) <= 0.05f);
	TestTrue(TEXT("Boostflug steigt ueber Start (nur Protokoll)"), BoostMaxZ > 400.f);
	TestTrue(TEXT("Globale nach Test wieder 1.0"), FMath::IsNearlyEqual(GetBFGravityScale(), 1.0f, 1e-4f) && FMath::IsNearlyEqual(GetBFBallMassScale(), 1.0f, 1e-4f));
	return true;
}

// P11-7: Balltreffer-Skalierung -bf.BallHitScale=<0.3..1.5> (Standard
// 1.0 = RL-Referenz). Parser/Klemmung, effektive MutatorConfig und
// Messungen ueber rohe BFRS-Arenen (Octane, Modus 0): Ball faehrt
// zentral auf die Frontflaeche des ruhenden Autos (beide in der
// Luft, Ballmitte auf Hitbox-Mittelhoehe), gemessen wird die
// Ausgangsgeschwindigkeit bei erster Umkehrung (vel.X > 0)
// und der Winkel gegen die X-Achse.
// Globale Skalierungen werden am Ende auf 1.0 zurueckgesetzt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterBallHitScale, TEXT("Blechfussball.Adapter.BallHitScale"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsAdapterBallHitScale::RunTest(const FString& Parameters)
{
	// --- Parser / Klemmung / Setter ---
	TestTrue(TEXT("-bf.BallHitScale=1.3 -> 1.3"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("-autobot -bf.BallHitScale=1.3 -physics=rocketsim")), 1.3f, 1e-4f));
	TestTrue(TEXT("-bf.BallHitScale=1.3 (URL-Fragment) -> 1.3"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("-physics=rocketsim -bf .BallHitScale=1.3")), 1.3f, 1e-4f));
	TestTrue(TEXT("nacktes BallHitScale=1.3 -> 1.3"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("BallHitScale=1.3")), 1.3f, 1e-4f));
	TestTrue(TEXT("-bf.BallHitScale=0.29 -> geklemmt 0.3"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("-bf.BallHitScale=0.29")), 0.3f, 1e-4f));
	TestTrue(TEXT("-bf.BallHitScale=2.0 -> geklemmt 1.5"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("-bf.BallHitScale=2.0")), 1.5f, 1e-4f));
	TestTrue(TEXT("-bf.BallHitScale=abc -> Standard 1.0"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("-bf.BallHitScale=abc")), 1.0f, 1e-4f));
	TestTrue(TEXT("ohne BallHitScale -> 1.0"), FMath::IsNearlyEqual(BFParseBallHitScaleFromCommandLine(TEXT("-autotrain -physics=rocketsim")), 1.0f, 1e-4f));
	TestTrue(TEXT("Standard ist BFConfig::BallHitScale = 1.0 (RL-Referenz)"), FMath::IsNearlyEqual(BFConfig::BallHitScale, 1.0f, 1e-4f));
	TestTrue(TEXT("BFClampBallHitScale(NaN) -> Standard 1.0"), FMath::IsNearlyEqual(BFClampBallHitScale(NAN), 1.0f, 1e-4f));
	SetBFBallHitScale(10.f);
	TestTrue(TEXT("Setter klemmt 10 -> 1.5"), FMath::IsNearlyEqual(GetBFBallHitScale(), 1.5f, 1e-4f));
	SetBFBallHitScale(NAN);
	TestTrue(TEXT("Setter NaN -> 1.0"), FMath::IsNearlyEqual(GetBFBallHitScale(), 1.0f, 1e-4f));
	SetBFBallHitScale(1.3f);
	TestTrue(TEXT("Getter nach Set 1.3"), FMath::IsNearlyEqual(GetBFBallHitScale(), 1.3f, 1e-4f));
	BFRS::SetBallHitScale(2.0f);
	TestTrue(TEXT("BFRS-Setter klemmt 2.0 -> 1.5"), FMath::IsNearlyEqual(BFRS::GetBallHitScale(), 1.5f, 1e-4f));
	BFRS::SetBallHitScale(NAN);
	TestTrue(TEXT("BFRS-Setter NaN -> 1.0"), FMath::IsNearlyEqual(BFRS::GetBallHitScale(), 1.0f, 1e-4f));
	SetBFBallHitScale(BFConfig::BallHitScale);
	BFRS::SetBallHitScale(1.0f);

	// --- Messung: frontaler Treffer, Ausgangsgeschwindigkeit + Winkel ---
	auto MeasureHit = [](float Scale, float Speed, float& OutSpeed, float& OutAngleDeg) -> bool
	{
		const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
		FString ExportError;
		if (!BFArenaGeometry::ExportRocketSimMesh(Root, ExportError)) return false;
		FString Err;
		if (!BFRS::Init(Root, Err)) return false;
		BFRS::SetBallMassScale(1.0f);
		BFRS::SetGravityScale(1.0f);
		BFRS::SetBallHitScale(Scale);
		BFRS::SetHitboxMode(0); // Octane-Referenz
		FString ArenaError;
		const int32 Arena = BFRS::CreateArena(120.f, &ArenaError);
		if (Arena < 0) return false;
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (Car < 0) { BFRS::DestroyArena(Arena); return false; }
		bool bOk = false;
		// Zentraler Treffer auf Hitbox-Mittelhoehe: Ballmitte
		// 61 uu ueber dem Auto-Ursprung (Hitbox-OffsetZ 43.95 +
		// Ruhehoehe 17.03). Auf dem Boden waere die Ballmitte
		// (93.15) ueber der Hitbox-Oberkante (~89.5) und der Ball
		// traefe nur die Kante. Deshalb Auto und Ball in der Luft:
		// Beide fallen gleich schnell, die relative Hoehe bleibt
		// waehrend des Anflugs konstant.
		// Heckseite (flach, im Gegensatz zur Rampe der Nase): Auto
		// um 180 Grad gedreht, Ball trifft zentral auf das Heck.
		if (BFRS::SetCarState(Arena, Car, FVector(0.f, -2000.f, 150.f), FQuat(FVector(0.f, 0.f, 1.f), PI), FVector::ZeroVector, FVector::ZeroVector, 33.f))
		{
			BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
			BFRS::SetBallState(Arena, FVector(600.f, -2000.f, 211.f), FQuat::Identity, FVector(-Speed, 0.f, 0.f));
			for (int32 i = 0; i < 240; ++i)
			{
				BFRS::Step(Arena, 1);
				BFRS::FBFRSBall Ball;
				if (BFRS::GetBallState(Arena, Ball) && Ball.Velocity.X > 0.f)
				{
					OutSpeed = Ball.Velocity.Size();
					OutAngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Ball.Velocity.X / FMath::Max(OutSpeed, 1e-6f), -1.f, 1.f)));
					bOk = true;
					break;
				}
			}
		}
		BFRS::DestroyArena(Arena);
		return bOk;
	};

	float Speed10 = 0.f, Speed08 = 0.f, Speed13 = 0.f, Speed10_2200 = 0.f, Speed13_2200 = 0.f;
	float Ang10 = 0.f, Ang08 = 0.f, Ang13 = 0.f, Ang10_2200 = 0.f, Ang13_2200 = 0.f;
	const bool b10 = MeasureHit(1.0f, 1400.f, Speed10, Ang10);
	const bool b08 = MeasureHit(0.8f, 1400.f, Speed08, Ang08);
	const bool b13 = MeasureHit(1.3f, 1400.f, Speed13, Ang13);
	const bool b10_2200 = MeasureHit(1.0f, 2200.f, Speed10_2200, Ang10_2200);
	const bool b13_2200 = MeasureHit(1.3f, 2200.f, Speed13_2200, Ang13_2200);
	// Effektive Config: BallHitExtraForceScale muss den gesetzten Wert tragen,
	// Ballmasse/Schwerkraft bleiben unveraendert.
	BFRS::FBFRSMutatorConfig Eff10, Eff13;
	bool bCfg10 = false, bCfg13 = false;
	{
		const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
		FString Err;
		if (BFRS::Init(Root, Err))
		{
			BFRS::SetBallMassScale(1.0f); BFRS::SetGravityScale(1.0f); BFRS::SetBallHitScale(1.0f); BFRS::SetHitboxMode(0);
			FString ArenaError;
			const int32 A = BFRS::CreateArena(120.f, &ArenaError);
			if (A >= 0) { bCfg10 = BFRS::GetEffectiveMutatorConfig(A, Eff10); BFRS::DestroyArena(A); }
			BFRS::SetBallHitScale(1.3f);
			const int32 B = BFRS::CreateArena(120.f, &ArenaError);
			if (B >= 0) { bCfg13 = BFRS::GetEffectiveMutatorConfig(B, Eff13); BFRS::DestroyArena(B); }
		}
	}

	// --- Globale zuruecksetzen ---
	SetBFBallHitScale(BFConfig::BallHitScale);
	BFRS::SetBallHitScale(1.0f);
	BFRS::SetBallMassScale(1.0f);
	BFRS::SetGravityScale(1.0f);
	BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
	SetBFHitboxMode(BFConfig::HitboxModeDefault);

	// --- Auswertung ---
	AddInfo(FString::Printf(TEXT("BallHitScale 1400: 1.0=%.1f (Winkel %.2f deg) 0.8=%.1f (%.2f) 1.3=%.1f (%.2f)"), Speed10, Ang10, Speed08, Ang08, Speed13, Ang13));
	AddInfo(FString::Printf(TEXT("BallHitScale 2200: 1.0=%.1f (Winkel %.2f deg) 1.3=%.1f (%.2f)"), Speed10_2200, Ang10_2200, Speed13_2200, Ang13_2200));
	TestTrue(TEXT("Treffer 1400 gemessen (1.0/0.8/1.3)"), b10 && b08 && b13);
	TestTrue(TEXT("Treffer 2200 gemessen (1.0/1.3)"), b10_2200 && b13_2200);
	// Verhaeltnisse dieser Messgeometrie (Hecktreffer in der Luft,
	// gemessen 26.12.): 0.8 -> 0.68, 1.3 -> 1.49 (1400) bzw. 1.41
	// (2200). Die Zusaetzliche Kraft dominiert hier den Rueckstoss
	// staerker als im Probe-Aufbau der Leitung (+13 %); die
	// Verhaeltnisse sind geometrieabhaengig, die monotone Wirkung
	// und die Groessenordnung sind die Regressionswache. Wird die
	// Skala nicht weitergegeben, liegen alle Verhaeltnisse bei 1.0.
	if (Speed10 > 0.f)
	{
		TestTrue(TEXT("0.8 bei 1400: Verhaeltnis 0.60..0.76"), Speed08 / Speed10 > 0.60f && Speed08 / Speed10 < 0.76f);
		TestTrue(TEXT("1.3 bei 1400: Verhaeltnis 1.38..1.55"), Speed13 / Speed10 > 1.38f && Speed13 / Speed10 < 1.55f);
		TestTrue(TEXT("Winkel 1400: 1.3 vs 1.0 innerhalb 10 Grad"), FMath::Abs(Ang13 - Ang10) <= 10.f);
	}
	if (Speed10_2200 > 0.f)
	{
		TestTrue(TEXT("1.3 bei 2200: Verhaeltnis 1.32..1.48"), Speed13_2200 / Speed10_2200 > 1.32f && Speed13_2200 / Speed10_2200 < 1.48f);
		TestTrue(TEXT("Winkel 2200: 1.3 vs 1.0 innerhalb 10 Grad"), FMath::Abs(Ang13_2200 - Ang10_2200) <= 10.f);
	}
	TestTrue(TEXT("Effektive Config gemessen (1.0 und 1.3)"), bCfg10 && bCfg13);
	if (bCfg10 && bCfg13)
	{
		TestTrue(TEXT("Config 1.0: BallHitExtraForceScale = 1.0"), FMath::IsNearlyEqual(Eff10.BallHitExtraForceScale, 1.0f, 1e-4f));
		TestTrue(TEXT("Config 1.3: BallHitExtraForceScale = 1.3"), FMath::IsNearlyEqual(Eff13.BallHitExtraForceScale, 1.3f, 1e-4f));
		TestTrue(TEXT("Config: BallMass unveraendert"), FMath::IsNearlyEqual(Eff13.BallMass, Eff10.BallMass, 1e-4f));
		TestTrue(TEXT("Config: Gravity unveraendert"), Eff13.Gravity.Equals(Eff10.Gravity, 1e-4f));
		TestTrue(TEXT("Config: BallWorldRestitution unveraendert"), FMath::IsNearlyEqual(Eff13.BallWorldRestitution, Eff10.BallWorldRestitution, 1e-4f));
	}
	TestTrue(TEXT("Globale nach Test wieder 1.0"), FMath::IsNearlyEqual(GetBFBallHitScale(), 1.0f, 1e-4f) && FMath::IsNearlyEqual(BFRS::GetBallHitScale(), 1.0f, 1e-4f));
	return true;
}

// P11-3: Hitbox-Modus -bf.HitboxMode=0|1 (Standard 1). Roh-BFRS-Arenen
// je Modus (RL-Skalierungen 1.0), damit die Messungen Reihenfolge-
// unabhaengig sind; der Adapter-Teil nutzt AddCar mit gepinntem Modus.
// RS-Koordinaten: Vorne = +RS.X, Z wie BF. Flips: Sprung, dann zweiter
// Sprung mit Richtungs-Input in der Luft (HasFlipped belegt den Flip).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsAdapterHitboxMode, TEXT("Blechfussball.Adapter.HitboxMode"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

namespace
{
	FString HitboxMeshRoot()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
	}

	// Frische Arena mit Auto im gegebenen Modus; Skalierungen RL-Standard.
	bool MakeHitboxArena(int32 Mode, int32& OutArena, int32& OutCar, FString& Err)
	{
		FString ExportError;
		if (!BFArenaGeometry::ExportRocketSimMesh(HitboxMeshRoot(), ExportError))
		{
			Err = ExportError;
			return false;
		}
		if (!BFRS::Init(HitboxMeshRoot(), Err)) return false;
		BFRS::SetBallMassScale(1.0f);
		BFRS::SetGravityScale(1.0f);
		BFRS::SetBallHitScale(1.0f); // P11-7: RL-Referenz
		BFRS::SetHitboxMode(Mode);
		FString ArenaError;
		OutArena = BFRS::CreateArena(120.f, &ArenaError);
		if (OutArena < 0) { Err = ArenaError; return false; }
		OutCar = BFRS::AddOctaneCar(OutArena, 0, 0);
		if (OutCar < 0)
		{
			BFRS::DestroyArena(OutArena);
			OutArena = -1;
			Err = TEXT("AddOctaneCar fehlgeschlagen");
			return false;
		}
		return true;
	}

	bool SettleOnGround(int32 Arena, int32 Car, const FVector& Pos)
	{
		if (!BFRS::SetCarState(Arena, Car, Pos, FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector, 33.f)) return false;
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 60);
		return true;
	}

	// Flip: erster Sprung, in der Luft zweiter Sprung mit Richtung.
	// Gibt true zurueck, wenn HasFlipped beobachtet wurde und das Auto
	// aufgerichtet am Boden zur Ruhe kommt. MaxZ/Hoehe wird protokolliert.
	bool DoFlip(int32 Arena, int32 Car, float Pitch, float Yaw, float Roll, float& OutMaxZ, float& OutRestZ)
	{
		if (!SettleOnGround(Arena, Car, FVector(0.f, -2000.f, 17.03f))) return false;
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, Pitch, Yaw, Roll, true, false, false);
		BFRS::Step(Arena, 1);
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		BFRS::Step(Arena, 12); // in der Luft
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, Pitch, Yaw, Roll, true, false, false);
		BFRS::Step(Arena, 2);
		BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		OutMaxZ = 17.03f;
		bool bFlipped = false;
		BFRS::FBFRSMappedCar S;
		for (int32 i = 0; i < 600; ++i) // 5 s beobachten, dann lang zur Ruhe
		{
			BFRS::Step(Arena, 1);
			if (BFRS::GetCarState(Arena, Car, S))
			{
				OutMaxZ = FMath::Max(OutMaxZ, S.Position.Z);
				bFlipped = bFlipped || S.HasFlipped;
			}
		}
		BFRS::Step(Arena, 240); // 2 s settle: Modus 1 braucht laenger
		if (!BFRS::GetCarState(Arena, Car, S)) return false;
		OutRestZ = S.Position.Z;
		const FVector Up = S.Rotation.RotateVector(FVector(0.f, 0.f, 1.f));
		const FVector Fwd = S.Rotation.RotateVector(FVector(1.f, 0.f, 0.f));
		return bFlipped && S.IsOnGround && FMath::Abs(OutRestZ - 17.03f) <= 1.0f && Up.Z > 0.8f && FMath::Abs(Fwd.Z) < 0.3f;
	}

	// Ball faehrt mit Speed von +X auf das ruhende Auto (Frontecke).
	// Liefert Ball-X beim ersten Kontakt (Vel.X aendert sich um > 100 uu/s;
	// P12f: die formnahe Compound-Hitbox trifft an der vorderen Dachkante
	// streifend, die X-Geschwindigkeit kehrt dort nicht immer um). -1 = kein Kontakt.
	float BallContactX(int32 Arena, int32 Car, float Speed)
	{
		if (!SettleOnGround(Arena, Car, FVector(0.f, -2000.f, 17.03f))) return -1.f;
		BFRS::SetBallState(Arena, FVector(600.f, -2000.f, 93.15f), FQuat::Identity, FVector(-Speed, 0.f, 0.f));
		for (int32 i = 0; i < 240; ++i)
		{
			BFRS::Step(Arena, 1);
			BFRS::FBFRSBall Ball;
			if (BFRS::GetBallState(Arena, Ball) && Ball.Velocity.X > -Speed + 100.f) return Ball.Position.X;
		}
		return -1.f;
	}

	// Rampenfahrt: Auto faehrt mit Anfangstempo nach +RS.X (Seitenwand/
	// Rampe bei |RS.X| = 4096, Fuss 3840) mit Vollgas.
	float RampMaxZ(int32 Arena, int32 Car, float Speed)
	{
		if (!BFRS::SetCarState(Arena, Car, FVector(3400.f, 300.f, 17.03f), FQuat::Identity, FVector(Speed, 0.f, 0.f), FVector::ZeroVector, 33.f)) return -1.f;
		BFRS::SetCarInput(Arena, Car, 1.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
		float MaxZ = 17.03f;
		for (int32 i = 0; i < 240; ++i)
		{
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar S;
			if (BFRS::GetCarState(Arena, Car, S)) MaxZ = FMath::Max(MaxZ, S.Position.Z);
		}
		return MaxZ;
	}
}

bool FBFPhysicsAdapterHitboxMode::RunTest(const FString& Parameters)
{
	// --- Parser / Profil-Standard / Konstanten (P12m: rl_nah = 0 Octane, custom = 1) ---
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	TestTrue(TEXT("-bf.HitboxMode=1 -> 1"), BFParseHitboxModeFromCommandLine(TEXT("-autobot -bf.HitboxMode=1 -physics=rocketsim")) == 1);
	TestTrue(TEXT("-bf.HitboxMode=0 -> 0"), BFParseHitboxModeFromCommandLine(TEXT("-autobot -bf.HitboxMode=0 -physics=rocketsim")) == 0);
	TestTrue(TEXT("-bf .HitboxMode=0 (URL-Fragment) -> 0"), BFParseHitboxModeFromCommandLine(TEXT("-physics=rocketsim -bf .HitboxMode=0")) == 0);
	TestTrue(TEXT("nacktes HitboxMode=0 -> 0"), BFParseHitboxModeFromCommandLine(TEXT("HitboxMode=0")) == 0);
	TestTrue(TEXT("-bf.HitboxMode=2 -> 2 (Compound)"), BFParseHitboxModeFromCommandLine(TEXT("-bf.HitboxMode=2")) == 2);
	TestTrue(TEXT("-bf.HitboxMode=3 -> 1 (unbekannt -> Standard 1)"), BFParseHitboxModeFromCommandLine(TEXT("-bf.HitboxMode=3")) == 1);
	TestTrue(TEXT("-bf.HitboxMode=abc -> Profil-Standard 0 (rl_nah, Octane)"), BFParseHitboxModeFromCommandLine(TEXT("-bf.HitboxMode=abc")) == 0);
	TestTrue(TEXT("ohne HitboxMode -> Profil-Standard 0 (rl_nah, Octane)"), BFParseHitboxModeFromCommandLine(TEXT("-autotrain -physics=rocketsim")) == 0);
	SetBFPhysicsProfile(EBFPhysicsProfile::Custom);
	TestTrue(TEXT("ohne HitboxMode -> Profil-Standard 1 (custom)"), BFParseHitboxModeFromCommandLine(TEXT("-autotrain -physics=rocketsim")) == 1);
	TestTrue(TEXT("-bf.HitboxMode=0 -> 0 (custom)"), BFParseHitboxModeFromCommandLine(TEXT("-bf.HitboxMode=0")) == 0);
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	TestTrue(TEXT("HitboxModeDefault = 1"), BFConfig::HitboxModeDefault == 1);
	TestTrue(TEXT("VisualHitbox = 209 x 116.6 x 57.1"), FMath::Abs(BFConfig::VisualHitboxLength - 209.f) < 1e-4f && FMath::Abs(BFConfig::VisualHitboxWidth - 116.6f) < 1e-4f && FMath::Abs(BFConfig::VisualHitboxHeight - 57.1f) < 1e-4f);
	TestTrue(TEXT("VisualHitbox-Versatz 13.876/0/43.95"), FMath::Abs(BFConfig::VisualHitboxOffsetX - 13.876f) < 1e-4f && FMath::Abs(BFConfig::VisualHitboxOffsetY) < 1e-4f && FMath::Abs(BFConfig::VisualHitboxOffsetZ - 43.95f) < 1e-4f);
	TestTrue(TEXT("VisualHitbox-Kanten Z 15.4 / 72.5"), FMath::Abs(BFConfig::VisualHitboxMinZ - 15.4f) < 1e-3f && FMath::Abs(BFConfig::VisualHitboxMaxZ - 72.5f) < 1e-3f);
	SetBFHitboxMode(0);
	TestTrue(TEXT("SetBFHitboxMode(0) -> 0"), GetBFHitboxMode() == 0);
	SetBFHitboxMode(2);
	TestTrue(TEXT("SetBFHitboxMode(2) -> 2"), GetBFHitboxMode() == 2);
	SetBFHitboxMode(3);
	TestTrue(TEXT("SetBFHitboxMode(3) -> 1"), GetBFHitboxMode() == 1);
	BFRS::SetHitboxMode(0);
	TestTrue(TEXT("BFRS::SetHitboxMode(0) -> 0"), BFRS::GetHitboxMode() == 0);
	BFRS::SetHitboxMode(2);
	TestTrue(TEXT("BFRS::SetHitboxMode(2) -> 2"), BFRS::GetHitboxMode() == 2);
	BFRS::SetHitboxMode(-1);
	TestTrue(TEXT("BFRS::SetHitboxMode(-1) -> 1"), BFRS::GetHitboxMode() == 1);

	// --- Ruhehoehe aller Modi (P12e: 2 = Compound-Hitbox) ---
	for (int32 Mode : { 0, 1, 2 })
	{
		int32 Arena = -1, Car = -1;
		FString Err;
		if (!TestTrue(FString::Printf(TEXT("Arena Modus %d"), Mode), MakeHitboxArena(Mode, Arena, Car, Err))) { AddInfo(TEXT("Fehler: ") + Err); continue; }
		if (TestTrue(FString::Printf(TEXT("Modus %d: auf Boden"), Mode), SettleOnGround(Arena, Car, FVector(0.f, -2000.f, 17.03f))))
		{
			BFRS::Step(Arena, 120);
			BFRS::FBFRSMappedCar S;
			if (TestTrue(FString::Printf(TEXT("Modus %d: Zustand lesbar"), Mode), BFRS::GetCarState(Arena, Car, S)))
			{
				AddInfo(FString::Printf(TEXT("Ruhehoehe Modus %d: Z=%.3f"), Mode, S.Position.Z));
				TestTrue(FString::Printf(TEXT("Modus %d: Ruhehoehe 17.03 +- 0.1"), Mode), FMath::Abs(S.Position.Z - 17.03f) <= 0.1f);
			}
		}
		BFRS::DestroyArena(Arena);
	}

	// --- Flips: vorwaerts (pitch -1), rueckwaerts (pitch +1), Seite (yaw +1) ---
	struct FlipCase { const TCHAR* Name; float Pitch, Yaw, Roll; };
	const FlipCase Flips[] = {
		{ TEXT("vorwaerts"), -1.f, 0.f, 0.f },
		{ TEXT("rueckwaerts"), 1.f, 0.f, 0.f },
		{ TEXT("seite"), 0.f, 1.f, 0.f },
	};
	for (int32 Mode : { 0, 1, 2 })
	{
		for (const FlipCase& F : Flips)
		{
			int32 Arena = -1, Car = -1;
			FString Err;
			if (!MakeHitboxArena(Mode, Arena, Car, Err)) { TestTrue(FString::Printf(TEXT("Flip %s Modus %d: Arena (%s)"), F.Name, Mode, *Err), false); continue; }
			float MaxZ = 0.f, RestZ = 0.f;
			const bool bOk = DoFlip(Arena, Car, F.Pitch, F.Yaw, F.Roll, MaxZ, RestZ);
			AddInfo(FString::Printf(TEXT("Flip %s Modus %d: maxZ=%.1f restZ=%.3f ok=%d"), F.Name, Mode, MaxZ, RestZ, bOk ? 1 : 0));
			TestTrue(FString::Printf(TEXT("Flip %s Modus %d landet auf Raedern"), F.Name, Mode), bOk);
			TestTrue(FString::Printf(TEXT("Flip %s Modus %d hebt ab (maxZ > Ruhe + 20)"), F.Name, Mode), MaxZ > 17.03f + 20.f);
			BFRS::DestroyArena(Arena);
		}
	}

	// --- Rampe: 500 / 1400 / 2300 uu/s, kein Hängenbleiben ---
	for (int32 Mode : { 0, 1, 2 })
	{
		for (float Speed : { 500.f, 1400.f, 2300.f })
		{
			int32 Arena = -1, Car = -1;
			FString Err;
			if (!MakeHitboxArena(Mode, Arena, Car, Err)) { TestTrue(FString::Printf(TEXT("Rampe %s Modus %d: Arena (%s)"), *FString::Printf(TEXT("%.0f uu/s"), Speed), Mode, *Err), false); continue; }
			const float MaxZ = RampMaxZ(Arena, Car, Speed);
			AddInfo(FString::Printf(TEXT("Rampe Modus %d bei %.0f uu/s: maxZ=%.1f"), Mode, Speed, MaxZ));
			TestTrue(FString::Printf(TEXT("Rampe Modus %d bei %.0f uu/s klettert (maxZ > 200)"), Mode, Speed), MaxZ > 200.f);
			BFRS::DestroyArena(Arena);
		}
	}

	// --- P12i: Modus 2 klemmt nicht an Wandfuss-Rundung und Tor ---
	{
		int32 Arena = -1, Car = -1;
		FString Err;
		if (TestTrue(TEXT("P12i Wandfuss: Arena"), MakeHitboxArena(2, Arena, Car, Err)))
		{
			// Langsamer Ansatz (400 uu/s + Vollgas) an die Wandfuss-Rundung
			// (Fuss bei RS.x = 3840): Auto muss klettern, nicht haengen bleiben.
			BFRS::SetCarState(Arena, Car, FVector(3400.f, 300.f, 17.03f), FQuat::Identity, FVector(400.f, 0.f, 0.f), FVector::ZeroVector, 33.f);
			BFRS::SetCarInput(Arena, Car, 1.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
			float MaxZ = 17.03f;
			for (int32 i = 0; i < 480; ++i)
			{
				BFRS::Step(Arena, 1);
				BFRS::FBFRSMappedCar S;
				if (BFRS::GetCarState(Arena, Car, S)) MaxZ = FMath::Max(MaxZ, S.Position.Z);
			}
			AddInfo(FString::Printf(TEXT("P12i Wandfuss 400 Modus 2: maxZ=%.1f"), MaxZ));
			TestTrue(TEXT("P12i Modus 2 klettert an der Wandfuss-Rundung (maxZ > 500)"), MaxZ > 500.f);
			BFRS::DestroyArena(Arena);
		}
	}
	{
		int32 Arena = -1, Car = -1;
		FString Err;
		if (TestTrue(TEXT("P12i Tor: Arena"), MakeHitboxArena(2, Arena, Car, Err)))
		{
			// Gerade ins Tor (+RS.Y = BF +X; Torlinie RS.y = 5120, Rueckwand 6000).
			const FQuat Yaw90(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(90.f));
			BFRS::SetCarState(Arena, Car, FVector(0.f, 4520.f, 17.03f), Yaw90, FVector(0.f, 800.f, 0.f), FVector::ZeroVector, 33.f);
			BFRS::SetCarInput(Arena, Car, 1.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
			float MaxY = 4520.f;
			for (int32 i = 0; i < 360; ++i)
			{
				BFRS::Step(Arena, 1);
				BFRS::FBFRSMappedCar S;
				if (BFRS::GetCarState(Arena, Car, S)) MaxY = FMath::Max(MaxY, S.Position.Y);
			}
			AddInfo(FString::Printf(TEXT("P12i Tor Einfahrt Modus 2: maxY=%.1f"), MaxY));
			TestTrue(TEXT("P12i Modus 2 faehrt ins Tor (maxY > 5400)"), MaxY > 5400.f);
			BFRS::DestroyArena(Arena);
		}
	}

	// --- P12j: Stirnwand-Rampe laeuft am Torpfosten aus (keine Endkappe) ---
	{
		int32 Arena = -1, Car = -1;
		FString Err;
		if (TestTrue(TEXT("P12j Stirnwand-Rampe: Arena"), MakeHitboxArena(2, Arena, Car, Err)))
		{
			// Auf der Stirnwand-Rampe (BF X=4982, Y=1739, Z=52) mit 700 uu/s
			// Richtung -Y (BF) = +RS.X auf das Tor zu. Frueher stoppte die
			// Rampen-Endkappe am Torpfosten; jetzt rollt das Auto ueber die
			// Anfasung ins Tor (Torraum BF X > 5120).
			BFRS::SetCarState(Arena, Car, FVector(-1739.f, 4982.f, 52.f), FQuat::Identity, FVector(700.f, 0.f, 0.f), FVector::ZeroVector, 33.f);
			BFRS::SetCarInput(Arena, Car, 1.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
			FVector Last = FVector::ZeroVector;
			for (int32 i = 0; i < 600; ++i)
			{
				BFRS::Step(Arena, 1);
				BFRS::FBFRSMappedCar S;
				if (BFRS::GetCarState(Arena, Car, S)) Last = S.Position;
			}
			AddInfo(FString::Printf(TEXT("P12j Stirnwand-Rampe Modus 2: Ende RS=(%.1f, %.1f, %.1f) = BF (%.1f, %.1f, %.1f)"),
				Last.X, Last.Y, Last.Z, Last.Y, -Last.X, Last.Z));
			TestTrue(TEXT("P12j Modus 2 rollt ueber die Anfasung ins Tor (BF X > 5200)"), Last.Y > 5200.f);
			BFRS::DestroyArena(Arena);
		}
	}

	// --- P12g: Modus 2 = formnahe konvexe Huelle == BFConfig ---
	{
		int32 Arena = -1, Car = -1;
		FString Err;
		if (TestTrue(TEXT("Huelle Modus 2: Arena"), MakeHitboxArena(2, Arena, Car, Err)))
		{
			FVector WantVerts[BFConfig::ShapeHullVertexCount];
			BFConfig::BFGetShapeHullVertices(WantVerts);
			FVector Size, Offset;
			if (TestTrue(TEXT("Huelle: GetCarHitbox"), BFRS::GetCarHitbox(Arena, Car, Size, Offset)))
			{
				TestTrue(TEXT("Huelle: Diagnose-BBox == BFConfig"), (Size - FVector(BFConfig::ShapeHullBBoxSizeX, BFConfig::ShapeHullBBoxSizeY, BFConfig::ShapeHullBBoxSizeZ)).Size() < 0.01f &&
					(Offset - FVector(BFConfig::ShapeHullBBoxOffsetX, BFConfig::ShapeHullBBoxOffsetY, BFConfig::ShapeHullBBoxOffsetZ)).Size() < 0.01f);
			}
			TArray<FVector> HP;
			if (TestTrue(TEXT("Huelle: GetCarHullPoints"), BFRS::GetCarHullPoints(Arena, Car, HP)))
			{
				TestTrue(TEXT("Huelle: 10 Punkte (5 Profilpunkte x 2)"), HP.Num() == BFConfig::ShapeHullVertexCount);
				for (int32 v = 0; v < BFConfig::ShapeHullVertexCount && v < HP.Num(); ++v)
				{
					TestTrue(FString::Printf(TEXT("Huelle: Punkt %d == BFConfig"), v), (HP[v] - WantVerts[v]).Size() < 0.01f);
				}
			}
			TArray<FVector> ES, EO;
			if (TestTrue(TEXT("Huelle: GetCarExtraHitboxes"), BFRS::GetCarExtraHitboxes(Arena, Car, ES, EO)))
			{
				TestTrue(TEXT("Huelle: keine Extra-Boxen"), ES.Num() == 0 && EO.Num() == 0);
			}
			BFRS::DestroyArena(Arena);
		}
	}

	// --- Ballkontakt: Modus 0 vs 1 vs 2, Kontakt-X muss sich unterscheiden ---
	float Contact0[2] = { -1.f, -1.f }, Contact1[2] = { -1.f, -1.f }, Contact2[2] = { -1.f, -1.f };
	const float Speeds[2] = { 1400.f, 2200.f };
	for (int32 Mode : { 0, 1, 2 })
	{
		for (int32 i = 0; i < 2; ++i)
		{
			int32 Arena = -1, Car = -1;
			FString Err;
			if (!MakeHitboxArena(Mode, Arena, Car, Err)) { TestTrue(FString::Printf(TEXT("Ballkontakt %.0f Modus %d: Arena (%s)"), Speeds[i], Mode, *Err), false); continue; }
			const float ContactX = BallContactX(Arena, Car, Speeds[i]);
			if (Mode == 0) Contact0[i] = ContactX; else if (Mode == 1) Contact1[i] = ContactX; else Contact2[i] = ContactX;
			AddInfo(FString::Printf(TEXT("Ballkontakt Modus %d bei %.0f uu/s: Kontakt-X=%.1f"), Mode, Speeds[i], ContactX));
			TestTrue(FString::Printf(TEXT("Ballkontakt Modus %d bei %.0f uu/s gefunden"), Mode, Speeds[i]), ContactX > 0.f);
			BFRS::DestroyArena(Arena);
		}
	}
	TestTrue(TEXT("Modus 1 greift Ball fruher (Kontakt-X groesser, 1400)"), Contact1[0] > Contact0[0] + 10.f);
	TestTrue(TEXT("Modus 1 greift Ball fruher (Kontakt-X groesser, 2200)"), Contact1[1] > Contact0[1] + 10.f);
	TestTrue(TEXT("Modus 2 (Compound) trifft an anderer Stelle als Octane (1400)"), FMath::Abs(Contact2[0] - Contact0[0]) > 10.f);
	TestTrue(TEXT("Modus 2 (Compound) trifft an anderer Stelle als Octane (2200)"), FMath::Abs(Contact2[1] - Contact0[1]) > 10.f);

	// --- P11-7: Trägheit Modus 1 == Octane (Modus 0) +-1 % ---
	{
		FVector Inv0 = FVector::ZeroVector, Inv1 = FVector::ZeroVector, Inv2 = FVector::ZeroVector;
		bool b0 = false, b1 = false, b2 = false;
		for (int32 Mode : { 0, 1, 2 })
		{
			int32 Arena = -1, Car = -1;
			FString Err;
			if (!MakeHitboxArena(Mode, Arena, Car, Err)) { TestTrue(FString::Printf(TEXT("Traegheit Modus %d: Arena"), Mode), false); continue; }
			FVector Inv;
			const bool bOk = BFRS::GetCarInvInertiaDiag(Arena, Car, Inv);
			if (Mode == 0) { Inv0 = Inv; b0 = bOk; } else if (Mode == 1) { Inv1 = Inv; b1 = bOk; } else { Inv2 = Inv; b2 = bOk; }
			AddInfo(FString::Printf(TEXT("invInertiaDiag Modus %d: (%.6f, %.6f, %.6f)"), Mode, Inv.X, Inv.Y, Inv.Z));
			BFRS::DestroyArena(Arena);
		}
		if (TestTrue(TEXT("invInertiaDiag lesbar (Modus 0, 1 und 2)"), b0 && b1 && b2))
		{
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				const float A0 = (Axis == 0 ? Inv0.X : (Axis == 1 ? Inv0.Y : Inv0.Z));
				const float A1 = (Axis == 0 ? Inv1.X : (Axis == 1 ? Inv1.Y : Inv1.Z));
				const float A2 = (Axis == 0 ? Inv2.X : (Axis == 1 ? Inv2.Y : Inv2.Z));
				TestTrue(FString::Printf(TEXT("invInertiaDiag Achse %d: Modus 1 == Modus 0 +-1%% (%.6f vs %.6f)"), Axis, A1, A0),
					A0 > 0.f && FMath::Abs(A1 - A0) <= 0.01f * A0);
				TestTrue(FString::Printf(TEXT("invInertiaDiag Achse %d: Modus 2 == Modus 0 +-1%% (%.6f vs %.6f)"), Axis, A2, A0),
					A0 > 0.f && FMath::Abs(A2 - A0) <= 0.01f * A0);
			}
		}
	}

	// --- P11-7: Zentraler Balltreffer: |angVel| Modus 1 ~= Modus 0 ---
	{
		auto CentralHitAngVel = [](int32 Mode) -> float
		{
			int32 Arena = -1, Car = -1;
			FString Err;
			if (!MakeHitboxArena(Mode, Arena, Car, Err)) return -1.f;
			float Result = -1.f;
			if (SettleOnGround(Arena, Car, FVector(0.f, -2000.f, 17.03f)))
			{
				BFRS::SetBallState(Arena, FVector(600.f, -2000.f, 93.15f), FQuat::Identity, FVector(-1400.f, 0.f, 0.f));
				for (int32 i = 0; i < 240; ++i)
				{
					BFRS::Step(Arena, 1);
					BFRS::FBFRSBall Ball;
					if (BFRS::GetBallState(Arena, Ball) && Ball.Velocity.X > 0.f)
					{
						BFRS::FBFRSMappedCar S;
						if (BFRS::GetCarState(Arena, Car, S)) Result = S.AngularVelocity.Size();
						break;
					}
				}
			}
			BFRS::DestroyArena(Arena);
			return Result;
		};
		const float Ang0 = CentralHitAngVel(0);
		const float Ang1 = CentralHitAngVel(1);
		const float Ang2 = CentralHitAngVel(2);
		AddInfo(FString::Printf(TEXT("Zentraltreffer |angVel|: Modus 0=%.3f Modus 1=%.3f Modus 2=%.3f"), Ang0, Ang1, Ang2));
		TestTrue(TEXT("Zentraltreffer |angVel| gemessen (Modus 0, 1 und 2)"), Ang0 > 0.f && Ang1 > 0.f && Ang2 > 0.f);
		// Kein Verhaeltnis-Obergrenzwert: Modus 1 greift die Frontecke
		// bewusst weiter (Kontakt-X oben ~203 vs. ~150 uu), also wirkt
		// ein groesserer Hebelarm. Beweis fuer die Octane-Traegheit ist
		// invInertiaDiag oben (+-1 %); hier nur die Regressionswache.
		TestTrue(TEXT("Zentraltreffer |angVel| Modus 1 > 0,3 rad/s (kein Traegheits-Regression)"), Ang1 > 0.3f);
		TestTrue(TEXT("Zentraltreffer |angVel| Modus 1 > 0,5x Modus 0"), Ang0 > 0.f && Ang1 > 0.5f * Ang0);
		// P12e: Modus 2 greift tiefer an der Form an -> kleinerer Hebel als
		// die Octane-Box, aber mit Octane-Traegheit messbar (Regressionswache).
		TestTrue(TEXT("Zentraltreffer |angVel| Modus 2 > 0,05 rad/s"), Ang2 > 0.05f);
	}

	// --- Adapter: AddCar im Modus 1 ruht ebenfalls bei 17,03 ---
	SetBFBallMassScale(BFConfig::BallMassScale);
	SetBFGravityScale(BFConfig::GravityScale);
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (TestTrue(TEXT("Adapter Modus 1: Init + AddCar"), EnsureReadyMode(Phys, Err, 1)))
		{
			if (TestTrue(TEXT("Adapter Modus 1: Auto auf Boden"), PlaceOnGround(Phys, FVector(0.f, 0.f, 17.f))))
			{
				Phys.SetCarInput(0, MakeInput(0.f, 0.f, 0.f, 0.f, 0.f));
				StepSeconds(Phys, 1.f);
				FBFPhysCarState Out;
				if (TestTrue(TEXT("Adapter Modus 1: Zustand lesbar"), Phys.GetCarState(0, Out)))
				{
					AddInfo(FString::Printf(TEXT("Adapter Modus 1: Ruhehoehe Z=%.3f"), Out.Pos.Z));
					TestTrue(TEXT("Adapter Modus 1: Ruhehoehe 17.03 +- 0.1"), FMath::Abs(Out.Pos.Z - 17.03f) <= 0.1f);
				}
			}
		}
		else AddInfo(TEXT("Adapter-Fehler: ") + Err);
	}

	// --- Globale wieder auf Standard ---
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	SetBFHitboxMode(BFConfig::HitboxModeDefault);
	BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
	SetBFBallMassScale(BFConfig::BallMassScale);
	SetBFGravityScale(BFConfig::GravityScale);
	BFRS::SetBallMassScale(1.0f);
	BFRS::SetGravityScale(1.0f);
	BFRS::SetBallHitScale(1.0f);
	SetBFBallHitScale(BFConfig::BallHitScale);
	TestTrue(TEXT("Globale nach Test wieder Standard (Modus 1)"), GetBFHitboxMode() == 1 && BFRS::GetHitboxMode() == 1);
	return true;
}

// Hitbox-Klassen je Auto: Tabelle BFConfig::HitboxClasses gegen die Bibliothek,
// Ruhelage (FloorZ) gemessen, Katalog nur mit gueltigen Klassen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAdapterCarHitboxes, TEXT("Blechfussball.Adapter.CarHitboxes"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFAdapterCarHitboxes::RunTest(const FString& Parameters)
{
	for (int32 Class = 0; Class < BFConfig::HitboxClassCount; ++Class)
	{
		const BFConfig::FBFHitbox& H = BFConfig::BFGetHitbox(Class);
		FBFPhysicsRocketSim Phys;
		FString Err;
		SetBFHitboxMode(0);
		BFRS::SetHitboxMode(0);
		const bool bReady = Phys.Init(Err) && Phys.AddCar(0, 0, Class);
		SetBFHitboxMode(BFConfig::HitboxModeDefault);
		BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
		if (!TestTrue(TEXT("Init + AddCar"), bReady)) { AddInfo(Err); return false; }
		FString ArenaError;
		const int32 Arena = BFRS::CreateArena(120.f, &ArenaError);
		BFRS::SetHitboxMode(0);
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0, Class);
		BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
		FVector Size, Offset, Front, Rear;
		if (TestTrue(TEXT("Vorlage lesbar"), BFRS::GetCarHitbox(Arena, Car, Size, Offset) && BFRS::GetCarWheels(Arena, Car, Front, Rear)))
		{
			TestTrue(FString::Printf(TEXT("Klasse %d: Box"), Class), Size.Equals(FVector(H.Length, H.Width, H.Height), 0.01) && Offset.Equals(FVector(H.OffsetX, 0.f, H.OffsetZ), 0.01));
			TestTrue(FString::Printf(TEXT("Klasse %d: Raeder"), Class), Front.Equals(FVector(H.FrontX, H.FrontY, H.FrontRadius), 0.01) && Rear.Equals(FVector(H.RearX, H.RearY, H.RearRadius), 0.01));
		}
		BFRS::DestroyArena(Arena);
		PlaceOnGround(Phys, FVector(0.f, 1000.f, 18.f));
		StepSeconds(Phys, 2.f);
		FBFPhysCarState S;
		if (TestTrue(TEXT("Ruhelage lesbar"), Phys.GetCarState(0, S)))
		{
			AddInfo(FString::Printf(TEXT("Klasse %d Ruhelage: Z=%.3f Pitch=%.3f"), Class, S.Pos.Z, S.Rot.Rotator().Pitch));
			TestTrue(FString::Printf(TEXT("Klasse %d: FloorZ"), Class), S.bGrounded && FMath::Abs(S.Pos.Z + H.FloorZ) < 0.1);
		}
	}
	for (int32 i = 0; i < BFCarModelCount; ++i)
	{
		const int32 Class = BFGetVisualCarModel(i)->Hitbox;
		TestTrue(TEXT("Katalog: gueltige Hitbox-Klasse"), Class >= 0 && Class < BFConfig::HitboxClassCount);
	}
	return true;
}
