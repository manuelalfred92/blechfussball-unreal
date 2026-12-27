// P1 - Physik-Messstand: misst FBFSim direkt (ohne Welt), ohne Physik zu aendern.
// Tests sollen NICHT wegen Abweichungen fehlschlagen - sie messen die Ausgangslage.
// Nur fehlgeschlagene Sanity-Pruefungen (Sim nicht ausfuehrbar) sind Fehler.
// Jede Messung wird per AddInfo als "MESSWERT ..." ins Log und angehaengt in
// Saved/PhysicsTests/messwerte.txt geschrieben.
#include "../BFSim.h"
#include "../BFConfig.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
	constexpr float Dt = 1.f / 120.f;

	FString MesswertDir()
	{
		return FPaths::ProjectSavedDir() / TEXT("PhysicsTests");
	}

	FString MesswertPath()
	{
		return MesswertDir() / TEXT("messwerte.txt");
	}

	void AppendMesswert(const FString& Line)
	{
		IFileManager::Get().MakeDirectory(*MesswertDir(), true);
		FFileHelper::SaveStringToFile(Line + TEXT("\n"), *MesswertPath(), FFileHelper::EEncodingOptions::ForceUTF8, &IFileManager::Get(), FILEWRITE_Append);
	}

	void EmitNum(FAutomationTestBase* Test, const FString& Name, float Ist, const FString& Einheit, float Soll)
	{
		const FString Line = FString::Printf(TEXT("MESSWERT %s: Ist=%.2f %s | Soll=%.2f %s | Abweichung=%.2f"),
			*Name, Ist, *Einheit, Soll, *Einheit, Ist - Soll);
		Test->AddInfo(Line);
		AppendMesswert(Line);
	}

	void EmitStr(FAutomationTestBase* Test, const FString& Name, const FString& Ist, const FString& IstEinheit,
		const FString& Soll, const FString& SollEinheit, const FString& Abweichung)
	{
		const FString Line = FString::Printf(TEXT("MESSWERT %s: Ist=%s %s | Soll=%s %s | Abweichung=%s"),
			*Name, *Ist, *IstEinheit, *Soll, *SollEinheit, *Abweichung);
		Test->AddInfo(Line);
		AppendMesswert(Line);
	}

	void InitSim(FBFSim& Sim)
	{
		TArray<FString> Names;
		Names.Add(TEXT("A"));
		Names.Add(TEXT("B"));
		Sim.Setup(1, Names);
		Sim.Start();
		Sim.State = EBFMatchState::Playing;
	}

	TArray<FBFInput> MakeInputs(const FBFInput& First)
	{
		TArray<FBFInput> Inputs;
		Inputs.Add(First);
		Inputs.Add(FBFInput());
		return Inputs;
	}

	void StepSim(FBFSim& Sim, const FBFInput& First)
	{
		Sim.Step(Dt, MakeInputs(First));
	}

	void WaitSim(FBFSim& Sim, float Seconds)
	{
		const int32 Ticks = FMath::Max(0, FMath::RoundToInt(Seconds / Dt));
		for (int32 i = 0; i < Ticks; ++i) StepSim(Sim, FBFInput());
	}

	float JumpTheoreticalHeight()
	{
		return BFConfig::JumpImpulse * BFConfig::JumpImpulse / (2.f * BFConfig::CarGravity);
	}

	struct FJumpResult
	{
		float MaxHeight = 0.f;          // ueber Ruhelage (Pos.Z - CarRestOffset)
		float HeightAtDouble = 0.f;     // Hoehe unmittelbar vor Doppelsprung
		float MaxBeforeDouble = 0.f;    // Hoechste Hoehe vor Doppelsprung
	};

	FJumpResult RunJump(bool bHeld, bool bDoubleJump)
	{
		FJumpResult Result;
		FBFSim Sim;
		InitSim(Sim);
		WaitSim(Sim, 0.5f);
		const float RestZ = Sim.Cars[0].Pos.Z;
		const int32 HeldTicks = FMath::RoundToInt(0.24f / Dt);      // 29 Ticks
		const int32 DoubleTick = FMath::RoundToInt(0.25f / Dt);     // Tick 30 (0-based)
		bool bDoubleDone = false;
		for (int32 Tick = 0; Tick < 360; ++Tick) // bis 3 s nach Sprungbeginn
		{
			FBFInput In;
			if (bHeld)
			{
				In.Jump = Tick < HeldTicks;
			}
			else if (bDoubleJump)
			{
				In.Jump = (Tick == 0) || (!bDoubleDone && Tick == DoubleTick);
			}
			else
			{
				In.Jump = (Tick == 0);
			}
			if (bDoubleJump && Tick == DoubleTick)
			{
				Result.HeightAtDouble = Sim.Cars[0].Pos.Z - RestZ;
				Result.MaxBeforeDouble = Result.MaxHeight;
				bDoubleDone = true;
			}
			StepSim(Sim, In);
			Result.MaxHeight = FMath::Max(Result.MaxHeight, Sim.Cars[0].Pos.Z - RestZ);
		}
		return Result;
	}
}

// a) Beschleunigung Gas ohne Boost
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestAcceleration, TEXT("Blechfussball.Physics.Acceleration"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestAcceleration::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		// Anstossposition ist durch Setup/Start gesetzt; hier 0.5 s warten.
		WaitSim(Sim, 0.5f);
		// Sicherstellen: KickoffPosition(1,0) (Setup nutzt sie).
		{
			FVector P; float Y;
			FBFSim::KickoffPosition(1, 0, P, Y);
			(void)P; (void)Y;
		}
		float TimeTo1000 = -1.f, TimeToMax = -1.f, SpeedAt1 = -1.f, SpeedAt5 = -1.f;
		FBFInput In; In.Throttle = 1.f; In.Boost = false;
		for (int32 Tick = 0; Tick < 720; ++Tick) // bis 6 s
		{
			StepSim(Sim, In);
			const float Elapsed = (Tick + 1) * Dt;
			const float Speed = Sim.Cars[0].Speed();
			if (TimeTo1000 < 0.f && Speed >= 1000.f) TimeTo1000 = Elapsed;
			if (TimeToMax < 0.f && Speed >= BFConfig::MaxSpeed - 0.01f) TimeToMax = Elapsed;
			if (SpeedAt1 < 0.f && Elapsed >= 1.f) SpeedAt1 = Speed;
			if (SpeedAt5 < 0.f && Elapsed >= 5.f) SpeedAt5 = Speed;
			if (Elapsed >= 5.f && TimeTo1000 >= 0.f && TimeToMax >= 0.f) break;
		}
		EmitStr(this, TEXT("Beschleunigung_Zeit_bis_1000"), FString::Printf(TEXT("%.3f"), TimeTo1000 < 0.f ? 6.f : TimeTo1000), TEXT("s"),
			TEXT("kein Referenzwert"), TEXT("-"), TEXT("--"));
		EmitStr(this, TEXT("Beschleunigung_Zeit_bis_MaxSpeed_1410"), FString::Printf(TEXT("%.3f"), TimeToMax < 0.f ? 6.f : TimeToMax), TEXT("s"),
			TEXT("kein Referenzwert"), TEXT("-"), TEXT("--"));
		EmitNum(this, TEXT("Beschleunigung_Tempo_nach_1s"), SpeedAt1 < 0.f ? 0.f : SpeedAt1, TEXT("uu/s"), BFConfig::MaxSpeed);
		EmitNum(this, TEXT("Beschleunigung_Tempo_nach_5s"), SpeedAt5 < 0.f ? 0.f : SpeedAt5, TEXT("uu/s"), BFConfig::MaxSpeed);
		return true;
}

// b) Boost-Hoechsttempo am Boden
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestBoostGround, TEXT("Blechfussball.Physics.BoostGround"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestBoostGround::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		Sim.Cars[0].Boost = BFConfig::BoostMax; // voll geladen, damit Hoechsttempo messbar ist
		FBFInput In; In.Throttle = 1.f; In.Boost = true;
		float PeakSpeed = 0.f;
		for (int32 Tick = 0; Tick < FMath::RoundToInt(5.f / Dt); ++Tick)
		{
			StepSim(Sim, In);
			PeakSpeed = FMath::Max(PeakSpeed, Sim.Cars[0].Speed());
		}
		EmitNum(this, TEXT("Boost_Hoechsttempo_Peak"), PeakSpeed, TEXT("uu/s"), BFConfig::BoostMaxSpeed);
		EmitNum(this, TEXT("Boost_Tempo_nach_5s"), Sim.Cars[0].Speed(), TEXT("uu/s"), BFConfig::BoostMaxSpeed);
		EmitNum(this, TEXT("Boost_Vorrat_nach_5s"), Sim.Cars[0].Boost, TEXT("Boost"), 0.f);
		return true;
	}

// c) Sprung kurz / gehalten / Doppelsprung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestJump, TEXT("Blechfussball.Physics.Jump"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestJump::RunTest(const FString& Parameters)
{
		const FJumpResult Short = RunJump(false, false);
		const FJumpResult Held = RunJump(true, false);
		const FJumpResult Double = RunJump(false, true);
		const float Soll = JumpTheoreticalHeight();
		EmitNum(this, TEXT("Sprung_kurz_Maxhoehe"), Short.MaxHeight, TEXT("uu"), Soll);
		EmitNum(this, TEXT("Sprung_gehalten_Maxhoehe"), Held.MaxHeight, TEXT("uu"), Soll);
		EmitNum(this, TEXT("Sprung_Halten_Differenz_gehalten_minus_kurz"), Held.MaxHeight - Short.MaxHeight, TEXT("uu"), 0.f);
		EmitNum(this, TEXT("Doppelsprung_Gesamt_Maxhoehe"), Double.MaxHeight, TEXT("uu"), Soll);
		EmitNum(this, TEXT("Doppelsprung_Zusaetzlich_gegenueber_Kurz"), Double.MaxHeight - Short.MaxHeight, TEXT("uu"), 0.f);
		EmitNum(this, TEXT("Doppelsprung_Zusaetzlich_gegenueber_Hoehe_vor_Doppelsprung"), Double.MaxHeight - Double.HeightAtDouble, TEXT("uu"), 0.f);
		EmitNum(this, TEXT("Doppelsprung_Maxhoehe_vor_Doppelsprung"), Double.MaxBeforeDouble, TEXT("uu"), Soll);
		return true;
	}

// d) Ball-Fall
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestBallFall, TEXT("Blechfussball.Physics.BallFall"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestBallFall::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		Sim.Ball.Pos = FVector(0.f, 0.f, 1000.f);
		Sim.Ball.Vel = FVector::ZeroVector;
		Sim.Ball.AngVel = FVector::ZeroVector;
		WaitSim(Sim, 0.5f);
		EmitNum(this, TEXT("Ballfall_VelZ_nach_0.5s"), Sim.Ball.Vel.Z, TEXT("uu/s"), -BFConfig::BallGravity * 0.5f);
		EmitNum(this, TEXT("Ballfall_EffBeschleunigung"), -Sim.Ball.Vel.Z / 0.5f, TEXT("uu/s^2"), BFConfig::BallGravity);
		return true;
	}

// e) Ball-Rueckprall
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestBallBounce, TEXT("Blechfussball.Physics.BallBounce"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestBallBounce::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		Sim.Ball.Pos = FVector(0.f, 0.f, 1000.f);
		Sim.Ball.Vel = FVector::ZeroVector;
		Sim.Ball.AngVel = FVector::ZeroVector;
		bool bBounced = false;
		bool bPeakDone = false;
		float PeakPosZ = BFConfig::BallRadius;
		float PrevVelZ = 0.f;
		for (int32 Tick = 0; Tick < FMath::RoundToInt(6.f / Dt) && !bPeakDone; ++Tick)
		{
			StepSim(Sim, FBFInput());
			if (!bBounced)
			{
				if (PrevVelZ < 0.f && Sim.Ball.Pos.Z <= BFConfig::BallRadius + 0.5f && Sim.Ball.Vel.Z > 0.f)
				{
					bBounced = true;
					PeakPosZ = Sim.Ball.Pos.Z;
				}
			}
			else
			{
				PeakPosZ = FMath::Max(PeakPosZ, Sim.Ball.Pos.Z);
				if (Sim.Ball.Vel.Z < 0.f) bPeakDone = true;
			}
			PrevVelZ = Sim.Ball.Vel.Z;
		}
		const float FallHeight = 1000.f - BFConfig::BallRadius;
		const float BounceHeight = bBounced ? PeakPosZ - BFConfig::BallRadius : 0.f;
		const float Ratio = FallHeight > 0.f ? BounceHeight / FallHeight : 0.f;
		EmitNum(this, TEXT("Ball_Rueckprall_Maxhoehe"), BounceHeight, TEXT("uu"), FallHeight * BFConfig::BallRestitution * BFConfig::BallRestitution);
		EmitNum(this, TEXT("Ball_Rueckprall_Verhaeltnis"), Ratio, TEXT("Verhaeltnis"), BFConfig::BallRestitution * BFConfig::BallRestitution);
		EmitStr(this, TEXT("Ball_Rueckprall_Erstkontakt_Erreicht"), bBounced ? TEXT("ja") : TEXT("nein"), TEXT("-"), TEXT("ja"), TEXT("-"), bBounced ? TEXT("0") : TEXT("1"));
		return true;
	}

// f) Flughöhe mit Boost
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestFlight, TEXT("Blechfussball.Physics.Flight"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestFlight::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		WaitSim(Sim, 0.5f);
		const float RestZ = Sim.Cars[0].Pos.Z;
		float MaxHeight = 0.f;
		// Sprung 0.2 s gehalten
		{
			FBFInput In; In.Jump = true;
			for (int32 Tick = 0; Tick < FMath::RoundToInt(0.2f / Dt); ++Tick)
			{
				StepSim(Sim, In);
				MaxHeight = FMath::Max(MaxHeight, Sim.Cars[0].Pos.Z - RestZ);
			}
		}
		// Boost + Gas 1.0 s in der Luft (PitchVis ist nur Optik, Boost schiebt waagerecht)
		{
			FBFInput In; In.Throttle = 1.f; In.Boost = true;
			for (int32 Tick = 0; Tick < FMath::RoundToInt(1.f / Dt); ++Tick)
			{
				StepSim(Sim, In);
				MaxHeight = FMath::Max(MaxHeight, Sim.Cars[0].Pos.Z - RestZ);
			}
		}
		const float Horiz = FMath::Sqrt(Sim.Cars[0].Vel.X * Sim.Cars[0].Vel.X + Sim.Cars[0].Vel.Y * Sim.Cars[0].Vel.Y);
		EmitNum(this, TEXT("Flug_Maxhoehe_mit_Boost"), MaxHeight, TEXT("uu"), JumpTheoreticalHeight());
		EmitNum(this, TEXT("Flug_WaagerechtesTempo_nach_Boost"), Horiz, TEXT("uu/s"), BFConfig::BoostAccelAir * 1.f);
		EmitNum(this, TEXT("Flug_PitchVis_nach_Boost"), Sim.Cars[0].PitchVis, TEXT("rad"), -0.9f);
		return true;
	}

// g) Sprung direkt neben der Wand
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestWallJump, TEXT("Blechfussball.Physics.WallJump"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestWallJump::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		FSimCar& Car = Sim.Cars[0];
		Car.Pos = FVector(BFConfig::FieldHalfLength - 60.f - 1.f, 0.f, BFConfig::CarRestOffset);
		Car.Vel = FVector::ZeroVector;
		Car.Grounded = true;
		Car.PrevJump = false;
		Car.CanDoubleJump = true;
		WaitSim(Sim, 0.2f);
		const float RestZ = BFConfig::CarRestOffset;
		float MaxHeight = 0.f;
		float HeightAt05 = -1.f;
		// Sprung: 1 Tick, dann neutral bis insgesamt 1.0 s nach Sprungbeginn
		for (int32 Tick = 0; Tick < FMath::RoundToInt(1.f / Dt); ++Tick)
		{
			FBFInput In;
			In.Jump = (Tick == 0);
			StepSim(Sim, In);
			MaxHeight = FMath::Max(MaxHeight, Sim.Cars[0].Pos.Z - RestZ);
			if (HeightAt05 < 0.f && (Tick + 1) * Dt >= 0.5f) HeightAt05 = Sim.Cars[0].Pos.Z - RestZ;
		}
		EmitNum(this, TEXT("WandSprung_Maxhoehe"), MaxHeight, TEXT("uu"), JumpTheoreticalHeight());
		EmitNum(this, TEXT("WandSprung_Hoehe_nach_0.5s"), HeightAt05, TEXT("uu"), 0.f);
		EmitNum(this, TEXT("WandSprung_PosZ_nach_1.0s"), Sim.Cars[0].Pos.Z, TEXT("uu"), BFConfig::CarRestOffset);
		EmitNum(this, TEXT("WandSprung_Grounded_nach_1.0s"), Sim.Cars[0].Grounded ? 1.f : 0.f, TEXT("1=grounded"), 1.f);
		return true;
	}

// h) Ballkontakt-Höhe
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestBallContactHeight, TEXT("Blechfussball.Physics.BallContactHeight"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestBallContactHeight::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		FSimCar& Car = Sim.Cars[0];
		Car.Pos = FVector(0.f, 0.f, BFConfig::CarRestOffset);
		Car.Vel = FVector::ZeroVector;
		Car.YawDeg = 0.f;
		Car.Grounded = true;
		Car.PrevJump = false;
		Sim.Ball.Pos = FVector(0.f, 0.f, 400.f);
		Sim.Ball.Vel = FVector::ZeroVector;
		Sim.Ball.AngVel = FVector::ZeroVector;
		float MinPosZ = Sim.Ball.Pos.Z;
		for (int32 Tick = 0; Tick < FMath::RoundToInt(2.f / Dt); ++Tick)
		{
			StepSim(Sim, FBFInput());
			MinPosZ = FMath::Min(MinPosZ, Sim.Ball.Pos.Z);
		}
		// Soll: Hitbox-Oberkante nach REFERENZWERTE (17.01 + 20.755 + 38.659/2) + Ballradius
		const float Soll = 17.01f + 20.755f + 38.659f / 2.f + BFConfig::BallRadius;
		EmitNum(this, TEXT("Ballkontakt_MinPosZ"), MinPosZ, TEXT("uu"), Soll);
		EmitNum(this, TEXT("Ballkontakt_EndPosZ_nach_2s"), Sim.Ball.Pos.Z, TEXT("uu"), Soll);
		return true;
	}

// Zusatz i) Luftsteuerung: nur Gieren physikalisch, Nicken/Rollen nur Optik
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestAirSteering, TEXT("Blechfussball.Physics.AirSteering"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestAirSteering::RunTest(const FString& Parameters)
{
		FBFSim Sim;
		InitSim(Sim);
		if (!TestTrue(TEXT("Sanity: Cars vorhanden"), Sim.Cars.Num() >= 1)) return false;
		WaitSim(Sim, 0.5f);
		{
			FBFInput In; In.Jump = true;
			StepSim(Sim, In);
		}
		const float YawStart = Sim.Cars[0].YawDeg;
		{
			FBFInput In; In.Throttle = 1.f; In.Steer = 1.f; In.AirRoll = 1.f; In.Boost = true;
			for (int32 Tick = 0; Tick < FMath::RoundToInt(0.5f / Dt); ++Tick) StepSim(Sim, In);
		}
		float DeltaYaw = Sim.Cars[0].YawDeg - YawStart;
		if (DeltaYaw < 0.f) DeltaYaw += 360.f;
		EmitNum(this, TEXT("Luftsteuerung_DeltaYaw_nach_0.5s"), DeltaYaw, TEXT("Grad"), 3.2f * 57.2958f * 0.5f);
		EmitNum(this, TEXT("Luftsteuerung_PitchVis_nach_0.5s"), Sim.Cars[0].PitchVis, TEXT("rad"), -0.9f);
		EmitNum(this, TEXT("Luftsteuerung_RollVis_nach_0.5s"), Sim.Cars[0].RollVis, TEXT("rad"), 1.2f);
		return true;
	}

// P5b / P4-Auflage: alter Konstruktor spiegelt Pitch=Throttle, Yaw=Steer,
// Roll=AirRoll; neuer Konstruktor reicht drei verschiedene Werte durch.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestInputConstructors, TEXT("Blechfussball.Physics.InputConstructors"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestInputConstructors::RunTest(const FString& Parameters)
{
	const FBFInput Legacy(0.5f, -0.25f, true, false, true, 0.75f);
	TestEqual(TEXT("Legacy: Throttle"), Legacy.Throttle, 0.5f);
	TestEqual(TEXT("Legacy: Steer"), Legacy.Steer, -0.25f);
	TestEqual(TEXT("Legacy: Pitch spiegelt Throttle"), Legacy.Pitch, 0.5f);
	TestEqual(TEXT("Legacy: Yaw spiegelt Steer"), Legacy.Yaw, -0.25f);
	TestEqual(TEXT("Legacy: Roll spiegelt AirRoll"), Legacy.Roll, 0.75f);
	TestTrue(TEXT("Legacy: Jump/Boost/Drift"), Legacy.Jump && !Legacy.Boost && Legacy.Drift);

	const FBFInput Explicit(0.1f, 0.2f, false, true, false, 0.3f, -0.4f, 0.6f, -0.9f);
	TestEqual(TEXT("Neu: Throttle"), Explicit.Throttle, 0.1f);
	TestEqual(TEXT("Neu: Steer"), Explicit.Steer, 0.2f);
	TestEqual(TEXT("Neu: AirRoll"), Explicit.AirRoll, 0.3f);
	TestEqual(TEXT("Neu: Pitch"), Explicit.Pitch, -0.4f);
	TestEqual(TEXT("Neu: Yaw"), Explicit.Yaw, 0.6f);
	TestEqual(TEXT("Neu: Roll"), Explicit.Roll, -0.9f);
	TestTrue(TEXT("Neu: Pitch/Yaw/Roll verschieden"), Explicit.Pitch != Explicit.Yaw && Explicit.Yaw != Explicit.Roll);
	return true;
}

// P5b / P4-Auflage: Server_SendInput klemmt Achsen auf -1..1, NaN -> 0.
// Der Helper BFClampInputAxis wird hier direkt geprueft (die RPC-Schicht
// selbst ist nicht ohne Welt testbar).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsTestInputClamp, TEXT("Blechfussball.Physics.InputClamp"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsTestInputClamp::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Clamp: >1 -> 1"), BFClampInputAxis(2.5f), 1.f);
	TestEqual(TEXT("Clamp: <-1 -> -1"), BFClampInputAxis(-3.f), -1.f);
	TestEqual(TEXT("Clamp: im Bereich unveraendert"), BFClampInputAxis(0.5f), 0.5f);
	TestEqual(TEXT("Clamp: -1 bleibt -1"), BFClampInputAxis(-1.f), -1.f);
	TestEqual(TEXT("Clamp: NaN -> 0"), BFClampInputAxis(NAN), 0.f);
	return true;
}

