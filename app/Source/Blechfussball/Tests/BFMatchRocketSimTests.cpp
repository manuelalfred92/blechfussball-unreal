// P6 - Spielregeln an den RocketSim-Adapter (FBFSim mit IBFPhysics).
// Jeder Test waehlt RocketSim explizit und stellt Legacy danach wieder her.
// Die Legacy-Tests (Blechfussball.Physics.*) laufen unveraendert daneben.
#include "../BFSim.h"
#include "../BFPhysics.h"
#include "../BFPhysicsRocketSim.h"
#include "../BFDebug.h"
#include "../BFConfig.h"
#include "BFRocketSim.h"
#include "Misc/AutomationTest.h"

namespace
{
	constexpr float Dt = 1.f / 120.f;

	// Backend-Wahl mit garantierter Rueckstellung auf Legacy.
	struct RocketGuard
	{
		RocketGuard() { SetBFPhysicsBackend(EBFPhysBackend::RocketSim); }
		~RocketGuard() { SetBFPhysicsBackend(EBFPhysBackend::Legacy); }
	};

	void InitSim(FBFSim& Sim, bool bTraining = false, int32 TrainingMode = 0)
	{
		TArray<FString> Names;
		Names.Add(TEXT("A"));
		Names.Add(TEXT("B"));
		Sim.Setup(1, Names, bTraining, TrainingMode);
		Sim.Start();
		if (!bTraining) Sim.State = EBFMatchState::Playing; // Countdown ueberspringen
	}

	TArray<FBFInput> MakeInputs(const FBFInput& First)
	{
		TArray<FBFInput> Inputs;
		Inputs.Add(First);
		Inputs.Add(FBFInput());
		return Inputs;
	}

	TArray<FMatchEvent> StepSim(FBFSim& Sim, const FBFInput& First)
	{
		return Sim.Step(Dt, MakeInputs(First));
	}

	void WaitSim(FBFSim& Sim, float Seconds)
	{
		for (int32 i = 0; i < FMath::RoundToInt(Seconds / Dt); ++i) StepSim(Sim, FBFInput());
	}

	int32 CountEvents(const TArray<FMatchEvent>& Events, const FString& Type)
	{
		int32 Count = 0;
		for (const FMatchEvent& E : Events) if (E.Type == Type) ++Count;
		return Count;
	}

	TArray<FString> MakeNames(int32 Count)
	{
		TArray<FString> Names;
		for (int32 i = 0; i < Count; ++i) Names.Add(FString::Printf(TEXT("P%d"), i));
		return Names;
	}

	void SetupSim(FBFSim& Sim, int32 TeamSize, bool bTraining = false, int32 TrainingMode = 0)
	{
		Sim.Setup(TeamSize, MakeNames(TeamSize * 2), bTraining, TrainingMode);
		Sim.Start();
		if (!bTraining) Sim.State = EBFMatchState::Playing;
	}

	int32 StepInput(FBFSim& Sim, const FBFInput& Input, float Seconds, int32& OutHits, int32& OutDemos)
	{
		int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 i = 0; i < Steps; ++i)
		{
			for (const FMatchEvent& E : StepSim(Sim, Input))
			{
				if (E.Type == TEXT("hit")) ++OutHits;
				if (E.Type == TEXT("demolition")) ++OutDemos;
			}
		}
		return Steps;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimKickoffAndDrive, TEXT("Blechfussball.Match.KickoffAndDrive"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimKickoffAndDrive::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	TestTrue(TEXT("RocketSim-Backend aktiv"), Sim.bUseRocketSim);
	TestTrue(TEXT("Zwei Autos"), Sim.Cars.Num() == 2);
	TestTrue(TEXT("34 Pads (6 gross + 28 klein)"), Sim.Pads.Num() == 34);
	TestTrue(TEXT("State Playing"), Sim.State == EBFMatchState::Playing);
	const FVector StartPos = Sim.Cars[0].Pos;
	FBFInput In;
	In.Throttle = 1.f;
	for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt); ++i) StepSim(Sim, In);
	AddInfo(FString::Printf(TEXT("Kickoff-Fahrt: Start=(%.1f, %.1f) Ende=(%.1f, %.1f) Tempo=%.1f, Auto1-Tempo=%.1f"),
		StartPos.X, StartPos.Y, Sim.Cars[0].Pos.X, Sim.Cars[0].Pos.Y, Sim.Cars[0].Speed(), Sim.Cars[1].Speed()));
	TestTrue(TEXT("Auto 0 faehrt nach 1 s Gas > 900 uu/s"), Sim.Cars[0].Speed() > 900.f);
	TestTrue(TEXT("Auto 0 hat sich > 500 uu bewegt"), (Sim.Cars[0].Pos - StartPos).Size() > 500.f);
	TestTrue(TEXT("Auto 1 bleibt ohne Eingabe weitgehend stehen"), Sim.Cars[1].Speed() < 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimGoalOnce, TEXT("Blechfussball.Match.GoalOnce"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimGoalOnce::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	// P13: Ballstart hinter dem 1v1-Kickoff-Auto (X = 4608, Originalmass),
	// sonst kollidiert der Ball mit dem geparkten Auto statt ins Tor zu laufen.
	Sim.DebugSetBall(FVector(4783.f, 0.f, BFConfig::BallRadius), FVector(4000.f, 0.f, 0.f));
	int32 GoalEvents = 0;
	bool bSawGoal = false;
	for (int32 i = 0; i < 120 && !bSawGoal; ++i)
	{
		GoalEvents += CountEvents(StepSim(Sim, FBFInput()), TEXT("goal"));
		bSawGoal = GoalEvents > 0;
	}
	TestTrue(TEXT("Tor-Ereignis aufgetreten"), bSawGoal);
	TestTrue(TEXT("Stand 1:0 fuer Blau"), Sim.Score[0] == 1 && Sim.Score[1] == 0);
	// Sofort nach dem Tor: GoalPause aktiv und GoalScored gesetzt
	// (ResetKickoff am Ende der Torpause setzt GoalScored wieder zurueck).
	TestTrue(TEXT("GoalScored gesetzt"), Sim.GoalScored);
	TestTrue(TEXT("Torpause aktiv"), Sim.State == EBFMatchState::GoalPause);
	// Torpause durchschreiten: kein zweites Tor-Ereignis fuer dieselbe Ueberschreitung.
	for (int32 i = 0; i < 360; ++i) GoalEvents += CountEvents(StepSim(Sim, FBFInput()), TEXT("goal"));
	TestTrue(TEXT("Genau ein Tor-Ereignis je Ueberschreitung"), GoalEvents == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimPadPickup, TEXT("Blechfussball.Match.PadPickup"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimPadPickup::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	TestTrue(TEXT("Erstes Pad ist gross"), Sim.Pads.IsValidIndex(0) && Sim.Pads[0].Big);
	Sim.DebugSetCar(0, FVector(Sim.Pads[0].Pos.X, Sim.Pads[0].Pos.Y, BFConfig::CarRestOffset), 0.f, 33.f);
	int32 Pickups = 0;
	for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt); ++i)
		Pickups += CountEvents(StepSim(Sim, FBFInput()), TEXT("pickup"));
	AddInfo(FString::Printf(TEXT("Pad-Pickup: Ereignisse=%d, Boost=%.1f, Pad-aktiv=%s"),
		Pickups, Sim.Cars[0].Boost, Sim.Pads[0].Active ? TEXT("ja") : TEXT("nein")));
	TestTrue(TEXT("Pickup-Ereignis vom Adapter uebernommen"), Pickups >= 1);
	TestTrue(TEXT("Grosses Pad fuellt Boost auf > 90"), Sim.Cars[0].Boost > 90.f);
	TestTrue(TEXT("Pad nach Abholung inaktiv (Koordinaten-Mapping)"), !Sim.Pads[0].Active);
	// P12l (G3-Fehlerbericht): Bei vollem Boost (100) wird ein Pad NICHT
	// eingesammelt (wie RL und wie der Legacy-Messstand) - erst mit weniger
	// Boost wird es abgeholt.
	TestTrue(TEXT("Zweites Pad ist gross"), Sim.Pads.IsValidIndex(1) && Sim.Pads[1].Big);
	Sim.DebugSetCar(0, FVector(Sim.Pads[1].Pos.X, Sim.Pads[1].Pos.Y, BFConfig::CarRestOffset), 0.f, 100.f);
	int32 FullPickups = 0;
	for (int32 i = 0; i < FMath::RoundToInt(0.5f / Dt); ++i)
		FullPickups += CountEvents(StepSim(Sim, FBFInput()), TEXT("pickup"));
	AddInfo(FString::Printf(TEXT("Pad-Pickup bei 100 Boost: Ereignisse=%d, Boost=%.1f, Pad-aktiv=%s"),
		FullPickups, Sim.Cars[0].Boost, Sim.Pads[1].Active ? TEXT("ja") : TEXT("nein")));
	TestTrue(TEXT("Kein Pickup bei 100 Boost (Pad bleibt aktiv)"), FullPickups == 0 && Sim.Pads[1].Active);
	Sim.DebugSetCar(0, FVector(Sim.Pads[1].Pos.X, Sim.Pads[1].Pos.Y, BFConfig::CarRestOffset), 0.f, 33.f);
	int32 Pickups2 = 0;
	for (int32 i = 0; i < FMath::RoundToInt(0.5f / Dt); ++i)
		Pickups2 += CountEvents(StepSim(Sim, FBFInput()), TEXT("pickup"));
	AddInfo(FString::Printf(TEXT("Pad-Pickup mit 33 Boost: Ereignisse=%d, Boost=%.1f, Pad-aktiv=%s"),
		Pickups2, Sim.Cars[0].Boost, Sim.Pads[1].Active ? TEXT("ja") : TEXT("nein")));
	TestTrue(TEXT("Mit 33 Boost wird das Pad wieder abgeholt"), Pickups2 >= 1 && !Sim.Pads[1].Active);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimBallHitEvent, TEXT("Blechfussball.Match.BallHitEvent"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimBallHitEvent::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	Sim.DebugSetBall(FVector(0.f, 0.f, BFConfig::BallRadius + 2.f), FVector::ZeroVector);
	Sim.DebugSetCar(0, FVector(-300.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
	FBFInput In;
	In.Throttle = 1.f;
	int32 Hits = 0;
	int32 FirstHitSlot = -1;
	float FirstHitStrength = 0.f;
	float MaxBallVelX = 0.f;
	for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt); ++i)
	{
		for (const FMatchEvent& E : StepSim(Sim, In))
		{
			if (E.Type == TEXT("hit"))
			{
				if (Hits == 0) { FirstHitSlot = E.Slot; FirstHitStrength = E.Strength; }
				++Hits;
			}
		}
		MaxBallVelX = FMath::Max(MaxBallVelX, Sim.Ball.Vel.X);
	}
	AddInfo(FString::Printf(TEXT("BallHit: Ereignisse=%d, Slot=%d, Staerke=%.1f, LastTouch=%d, Ball-VelX-max=%.1f"),
		Hits, FirstHitSlot, FirstHitStrength, Sim.LastTouchSlot, MaxBallVelX));
	TestTrue(TEXT("BallHit-Ereignis abgeleitet"), Hits >= 1);
	TestTrue(TEXT("Treffer von Slot 0"), FirstHitSlot == 0);
	TestTrue(TEXT("Trefferstaerke > 100 uu/s"), FirstHitStrength > 100.f);
	TestTrue(TEXT("LastTouch = Slot 0"), Sim.LastTouchSlot == 0);
	TestTrue(TEXT("Ball wird in +X beschleunigt"), MaxBallVelX > 200.f);
	return true;
}

// P6-Nachtrag: Treffer-Lautstaerke nutzt eine gemeinsame Impuls-Einheit.
// HandleEvents spielt erst bei Strength > 20000 (Impuls, Masse*uu/s) und
// skaliert mit Strength / 120000. FBFSim ueberfuehrt den Adapter-Wert
// (Peak-|Delta v| in uu/s) mit BallMass in diese Einheit. Hier wird
// geprueft, dass ein schneller Ball ueber und ein langsamer Ball unter
// der Schwelle bleibt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimHitVolumeThreshold, TEXT("Blechfussball.Match.HitVolumeThreshold"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimHitVolumeThreshold::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	auto MaxHitStrength = [](float BallSpeedX)
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetCar(0, FVector(0.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
		Sim.DebugSetBall(FVector(-300.f, 0.f, BFConfig::BallRadius + 2.f), FVector(BallSpeedX, 0.f, 0.f));
		float MaxStrength = 0.f;
		for (int32 i = 0; i < FMath::RoundToInt(2.f / Dt); ++i)
		{
			for (const FMatchEvent& E : StepSim(Sim, FBFInput()))
			{
				if (E.Type == TEXT("hit")) MaxStrength = FMath::Max(MaxStrength, E.Strength);
			}
			if (MaxStrength > 0.f && BallSpeedX > 1000.f) break; // harter Treffer gefunden
		}
		return MaxStrength;
	};
	const float HardStrength = MaxHitStrength(2500.f);
	const float SoftStrength = MaxHitStrength(200.f);
	AddInfo(FString::Printf(TEXT("HitVolumeThreshold: hart (2500 uu/s) Strength=%.1f, sanft (200 uu/s) Strength=%.1f, Schwelle=20000"),
		HardStrength, SoftStrength));
	TestTrue(TEXT("Harter Treffer ueber der Schwelle 20000"), HardStrength > 20000.f);
	TestTrue(TEXT("Sanfter Kontakt unter der Schwelle 20000"), SoftStrength < 20000.f);
	TestTrue(TEXT("Harter Treffer staerker als sanfter Kontakt"), HardStrength > SoftStrength);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimTrainingModes, TEXT("Blechfussball.Match.TrainingModes"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimTrainingModes::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	for (int32 Mode = 0; Mode <= 2; ++Mode)
	{
		FBFSim Sim;
		InitSim(Sim, true, Mode);
		TestTrue(FString::Printf(TEXT("Modus %d: Training aktiv, Playing"), Mode), Sim.bTraining && Sim.State == EBFMatchState::Playing);
		TestTrue(FString::Printf(TEXT("Modus %d: zwei Autos (zweites geparkt)"), Mode), Sim.Cars.Num() == 2);
		if (Mode != 0)
		{
			// Start() spawnt den Trainingsball: Modus 1 bodennah, Modus 2 in der Luft.
			TestTrue(FString::Printf(TEXT("Modus %d: Trainingsball gesetzt"), Mode), Sim.Ball.Pos.X > 500.f);
			if (Mode == 2) TestTrue(TEXT("Modus 2: Ball in der Luft"), Sim.Ball.Pos.Z > 300.f);
			// P13: Start hinter dem 1v1-Kickoff-Auto (X = 4608), s. GoalOnce.
			Sim.DebugSetBall(FVector(4783.f, 0.f, BFConfig::BallRadius), FVector(4000.f, 0.f, 0.f));
			int32 Goals = 0;
			for (int32 i = 0; i < 120 && Goals == 0; ++i)
				Goals += CountEvents(StepSim(Sim, FBFInput()), TEXT("goal"));
			TestTrue(FString::Printf(TEXT("Modus %d: Trainings-Tor erkannt"), Mode), Goals >= 1 && Sim.TrainingGoals >= 1);
		}
		else
		{
			FBFInput In;
			In.Throttle = 1.f;
			for (int32 i = 0; i < FMath::RoundToInt(0.5f / Dt); ++i) StepSim(Sim, In);
			TestTrue(TEXT("Modus 0: Slot 0 faehrt"), Sim.Cars[0].Speed() > 500.f);
			TestTrue(TEXT("Modus 0: zweites Auto bleibt geparkt"), Sim.Cars[1].Speed() < 100.f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimMeasurement, TEXT("Blechfussball.Match.MeasurementRocketSim"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimMeasurement::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	// P11-3: Octane-Referenzwerte (Ballkontakt ~148 uu) - Hitbox-Modus 0
	// vor der ersten Arena/AddCar pinnen, Standard 1 danach wiederherstellen.
	SetBFHitboxMode(0);
	BFRS::SetHitboxMode(0);
	// Ruhelagen: Auto ~17 uu, Ball ~93.15 uu.
	{
		FBFSim Sim;
		InitSim(Sim);
		WaitSim(Sim, 0.5f);
		AddInfo(FString::Printf(TEXT("Ruhelage: Auto Z=%.2f, Ball Z=%.2f"), Sim.Cars[0].Pos.Z, Sim.Ball.Pos.Z));
		TestTrue(TEXT("Auto-Ruhelage 14..20 uu"), Sim.Cars[0].Pos.Z >= 14.f && Sim.Cars[0].Pos.Z <= 20.f);
		TestTrue(TEXT("Ball-Ruhelage 90..96 uu"), Sim.Ball.Pos.Z >= 90.f && Sim.Ball.Pos.Z <= 96.f);
	}
	// Ballfall: effektive Beschleunigung ~650 uu/s^2.
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetBall(FVector(0.f, 0.f, 1000.f), FVector::ZeroVector);
		WaitSim(Sim, 0.5f);
		const float Accel = -Sim.Ball.Vel.Z / 0.5f;
		AddInfo(FString::Printf(TEXT("Ballfall: EffBeschleunigung=%.1f uu/s^2 (VelZ nach 0.5s=%.1f)"), Accel, Sim.Ball.Vel.Z));
		TestTrue(TEXT("Ballfall 630..670 uu/s^2"), Accel >= 630.f && Accel <= 670.f);
	}
	// Rueckprall: zwei verwandte, aber verschiedene Metriken - nicht
	// verwechseln: (1) Hoehenverhaeltnis (Peakhoehe nach / Fallhoehe)
	// ~ Restitution^2 = 0.36 (Energie/Hoehe), (2) Normalgeschwindigkeits-
	// verhaeltnis |VelZ nach| / |VelZ vor| ~ Restitution = 0.6. Der
	// gemessene Wert 0.343 ist die Hoehenmetrik (1), keine Abweichung
	// von der Restitution. Beide werden gemessen und geloggt; die
	// Bestehende Schwelle 0.31..0.41 gilt weiter nur fuer die Hoehenmetrik.
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetBall(FVector(0.f, 0.f, 1000.f), FVector::ZeroVector);
		bool bBounced = false; bool bDone = false;
		float PeakZ = BFConfig::BallRadius; float PrevVelZ = 0.f;
		float VelBeforeBounce = 0.f; float VelAfterBounce = 0.f;
		for (int32 i = 0; i < FMath::RoundToInt(6.f / Dt) && !bDone; ++i)
		{
			StepSim(Sim, FBFInput());
			if (!bBounced)
			{
				// RocketSim-Ball ruht bei ~93.2 uu (nicht exakt BallRadius):
				// Kontakt-Erkennung mit +5 uu Toleranz.
				if (PrevVelZ < 0.f && Sim.Ball.Pos.Z <= BFConfig::BallRadius + 5.f && Sim.Ball.Vel.Z > 0.f) { bBounced = true; PeakZ = Sim.Ball.Pos.Z; VelBeforeBounce = PrevVelZ; VelAfterBounce = Sim.Ball.Vel.Z; }
			}
			else
			{
				PeakZ = FMath::Max(PeakZ, Sim.Ball.Pos.Z);
				if (Sim.Ball.Vel.Z < 0.f) bDone = true;
			}
			PrevVelZ = Sim.Ball.Vel.Z;
		}
		const float Ratio = (PeakZ - BFConfig::BallRadius) / (1000.f - BFConfig::BallRadius);
		const float NormalRatio = FMath::Abs(VelBeforeBounce) > 0.f ? FMath::Abs(VelAfterBounce) / FMath::Abs(VelBeforeBounce) : 0.f;
		AddInfo(FString::Printf(TEXT("Rueckprall: Hoehenverhaeltnis=%.3f (PeakZ=%.1f) Normalgeschwindigkeitsverhaeltnis=%.3f (VelZ vor=%.1f nach=%.1f)"), Ratio, PeakZ, NormalRatio, VelBeforeBounce, VelAfterBounce));
		TestTrue(TEXT("Rueckprall-Faktor 0.31..0.41"), bBounced && Ratio >= 0.31f && Ratio <= 0.41f);
	}
	// Tempo nach 1 s Gas ~1000 uu/s.
	{
		FBFSim Sim;
		InitSim(Sim);
		FBFInput In;
		In.Throttle = 1.f;
		for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt); ++i) StepSim(Sim, In);
		AddInfo(FString::Printf(TEXT("Gas 1 s: Tempo=%.1f uu/s"), Sim.Cars[0].Speed()));
		TestTrue(TEXT("Tempo nach 1 s 970..1035 uu/s"), Sim.Cars[0].Speed() >= 970.f && Sim.Cars[0].Speed() <= 1035.f);
	}
	// Boost-Hoechsttempo ~2300 uu/s.
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetCar(0, FVector(-3000.f, 0.f, BFConfig::CarRestOffset), 0.f, 100.f);
		FBFInput In;
		In.Throttle = 1.f; In.Boost = true;
		float Peak = 0.f;
		for (int32 i = 0; i < FMath::RoundToInt(4.f / Dt); ++i)
		{
			StepSim(Sim, In);
			Peak = FMath::Max(Peak, Sim.Cars[0].Speed());
		}
		AddInfo(FString::Printf(TEXT("Boost-Peak=%.1f uu/s"), Peak));
		TestTrue(TEXT("Boost-Peak 2280..2350 uu/s"), Peak >= 2280.f && Peak <= 2350.f);
	}
	// Gehalten Sprung hoeher als kurzer Sprung.
	{
		auto JumpHeight = [&](bool bHeld)
		{
			FBFSim Sim;
			InitSim(Sim);
			Sim.DebugSetCar(0, FVector(-300.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
			WaitSim(Sim, 0.3f);
			const float RestZ = Sim.Cars[0].Pos.Z;
			float MaxH = 0.f;
			for (int32 Tick = 0; Tick < FMath::RoundToInt(3.f / Dt); ++Tick)
			{
				FBFInput In;
				In.Jump = bHeld ? Tick < FMath::RoundToInt(0.24f / Dt) : Tick == 0;
				StepSim(Sim, In);
				MaxH = FMath::Max(MaxH, Sim.Cars[0].Pos.Z - RestZ);
			}
			return MaxH;
		};
		const float ShortH = JumpHeight(false);
		const float HeldH = JumpHeight(true);
		AddInfo(FString::Printf(TEXT("Sprung: kurz=%.1f uu, gehalten=%.1f uu"), ShortH, HeldH));
		TestTrue(TEXT("Gehalten Sprung > kurzer Sprung"), HeldH > ShortH);
	}
	// Air-Boost hebt das Auto ueber den Sprung-Apex hinaus: erst
	// gehaltenen Sprung bis zum Apex (VelZ wechselt zu negativ),
	// dann geschlossenes Pitch+Boost (Pitch ist Drehzahl-, kein
	// Stellungsregelung; Regelkreis auf PitchVis = +Forward.Z,
	// Ziel Forward.Z 0.65..0.85: PitchVis < 0.65 -> Pitch -1
	// (Nase hoch), PitchVis > 0.85 -> Pitch +1 (Nase runter)).
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetCar(0, FVector(-2000.f, 0.f, BFConfig::CarRestOffset), 0.f, 100.f);
		WaitSim(Sim, 0.3f);
		{
			FBFInput In; In.Jump = true;
			for (int32 i = 0; i < FMath::RoundToInt(0.24f / Dt); ++i) StepSim(Sim, In);
		}
		// Bis zum Apex warten (VelZ < 0).
		for (int32 i = 0; i < FMath::RoundToInt(2.f / Dt) && Sim.Cars[0].Vel.Z >= 0.f; ++i) StepSim(Sim, FBFInput());
		const float ApexZ = Sim.Cars[0].Pos.Z;
		float MaxZ = ApexZ;
		for (int32 i = 0; i < FMath::RoundToInt(2.0f / Dt); ++i)
		{
			FBFInput In;
			In.Throttle = 1.f; In.Boost = true;
			In.Pitch = Sim.Cars[0].PitchVis < 0.65f ? -1.f : (Sim.Cars[0].PitchVis > 0.85f ? 1.f : 0.f);
			StepSim(Sim, In);
			MaxZ = FMath::Max(MaxZ, Sim.Cars[0].Pos.Z);
		}
		AddInfo(FString::Printf(TEXT("Air-Boost: ApexZ=%.1f, MaxZ=%.1f"), ApexZ, MaxZ));
		TestTrue(TEXT("Air-Boost hebt > 10 uu ueber den Apex"), MaxZ > ApexZ + 10.f);
	}
	// Sprung neben der Endwand: Hoehe deutlich > 0.
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetCar(0, FVector(BFConfig::FieldHalfLength - 61.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
		WaitSim(Sim, 0.2f);
		const float RestZ = Sim.Cars[0].Pos.Z;
		float MaxH = 0.f;
		for (int32 Tick = 0; Tick < FMath::RoundToInt(1.f / Dt); ++Tick)
		{
			FBFInput In;
			In.Jump = Tick == 0;
			StepSim(Sim, In);
			MaxH = FMath::Max(MaxH, Sim.Cars[0].Pos.Z - RestZ);
		}
		AddInfo(FString::Printf(TEXT("WandSprung: MaxHoehe=%.1f uu"), MaxH));
		TestTrue(TEXT("Wand-Sprunghoehe > 20 uu"), MaxH > 20.f);
	}
	// Ballkontakt-Hoehe auf dem Auto ~148 uu.
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.DebugSetCar(0, FVector(0.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
		Sim.DebugSetBall(FVector(0.f, 0.f, 400.f), FVector::ZeroVector);
		float MinZ = 1e9f;
		for (int32 i = 0; i < FMath::RoundToInt(2.f / Dt); ++i)
		{
			StepSim(Sim, FBFInput());
			MinZ = FMath::Min(MinZ, Sim.Ball.Pos.Z);
		}
		AddInfo(FString::Printf(TEXT("Ballkontakt: MinPosZ=%.1f uu (Soll ~148)"), MinZ));
		TestTrue(TEXT("Ballkontakt-Hoehe 130..170 uu"), MinZ >= 130.f && MinZ <= 170.f);
	}
	SetBFHitboxMode(BFConfig::HitboxModeDefault);
	BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
	return true;
}

// P7a-1: Formatwechsel darf keine Restautos in der Arena behalten.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimFormatChangeCarCount, TEXT("Blechfussball.Match.FormatChangeCarCount"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimFormatChangeCarCount::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	Sim.Setup(2, MakeNames(4));
	TestTrue(TEXT("2v2: 4 Autos im Sim"), Sim.Cars.Num() == 4);
	TestTrue(TEXT("2v2: 4 Autos im Adapter"), Sim.PhysicsCarCount() == 4);
	Sim.Setup(1, MakeNames(2));
	TestTrue(TEXT("2v2->1v1: 2 Autos im Sim"), Sim.Cars.Num() == 2);
	TestTrue(TEXT("2v2->1v1: 2 Autos im Adapter, keine Restautos"), Sim.PhysicsCarCount() == 2);
	Sim.Setup(1, MakeNames(2), true);
	TestTrue(TEXT("1v1->Training: 2 Autos im Adapter"), Sim.PhysicsCarCount() == 2);
	Sim.Setup(2, MakeNames(4));
	TestTrue(TEXT("Training->2v2: 4 Autos im Adapter"), Sim.PhysicsCarCount() == 4);
	return true;
}

// P7a-2: PitchVis/RollVis-Zeichen wie Legacy (PitchVis negativ = Nase runter,
// RollVis positiv = rechte Seite tiefer).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimPitchRollSigns, TEXT("Blechfussball.Match.PitchRollSigns"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimPitchRollSigns::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	Sim.DebugSetCar(0, FVector(0.f, 0.f, 500.f), 0.f, 33.f);
	FBFInput PitchIn;
	PitchIn.Pitch = 1.f;
	for (int32 i = 0; i < FMath::RoundToInt(0.3f / Dt); ++i) StepSim(Sim, PitchIn);
	AddInfo(FString::Printf(TEXT("Pitch +1 in Luft: PitchVis=%.3f, Grounded=%d"), Sim.Cars[0].PitchVis, Sim.Cars[0].Grounded ? 1 : 0));
	TestTrue(TEXT("In der Luft"), !Sim.Cars[0].Grounded);
	TestTrue(TEXT("Pitch +1: PitchVis < 0 (Nase runter)"), Sim.Cars[0].PitchVis < -0.05f);
	Sim.DebugSetCar(0, FVector(0.f, 0.f, 500.f), 0.f, 33.f);
	FBFInput RollIn;
	RollIn.Roll = 1.f;
	for (int32 i = 0; i < FMath::RoundToInt(0.3f / Dt); ++i) StepSim(Sim, RollIn);
	AddInfo(FString::Printf(TEXT("Roll +1 in Luft: RollVis=%.3f"), Sim.Cars[0].RollVis));
	TestTrue(TEXT("Roll +1: RollVis > 0 (rechte Seite tiefer)"), Sim.Cars[0].RollVis > 0.05f);
	return true;
}

// P7a-3: DebugSetBall/DebugSetCar (R/T im Training) ueberleben den naechsten Step.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimTrainingResetSurvivesStep, TEXT("Blechfussball.Match.TrainingResetSurvivesStep"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimTrainingResetSurvivesStep::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim, true, 0);
	const FVector BallTarget(1000.f, 500.f, BFConfig::BallRadius + 2.f);
	const FVector CarTarget(-1000.f, 0.f, BFConfig::CarRestOffset);
	Sim.DebugSetBall(BallTarget, FVector::ZeroVector);
	Sim.DebugSetCar(0, CarTarget, 0.f, BFConfig::BoostStart);
	WaitSim(Sim, 0.3f);
	AddInfo(FString::Printf(TEXT("Training-Reset: Ball=(%.1f, %.1f, %.1f) Auto=(%.1f, %.1f, %.1f)"),
		Sim.Ball.Pos.X, Sim.Ball.Pos.Y, Sim.Ball.Pos.Z, Sim.Cars[0].Pos.X, Sim.Cars[0].Pos.Y, Sim.Cars[0].Pos.Z));
	TestTrue(TEXT("Ball bleibt nach Step nahe am Reset-Ort"), (Sim.Ball.Pos - BallTarget).Size() < 30.f);
	TestTrue(TEXT("Auto bleibt nach Step nahe am Reset-Ort"), (Sim.Cars[0].Pos - CarTarget).Size() < 30.f);
	TestTrue(TEXT("Zweites Auto bleibt geparkt"), Sim.Cars[1].Speed() < 100.f);
	return true;
}

// P7a-4: Nur das beruehrende Auto meldet einen BallHit.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimBallHitOnlyTouchingCar, TEXT("Blechfussball.Match.BallHitOnlyTouchingCar"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimBallHitOnlyTouchingCar::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	Sim.DebugSetBall(FVector(0.f, 0.f, BFConfig::BallRadius + 2.f), FVector::ZeroVector);
	Sim.DebugSetCar(0, FVector(-300.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
	// Auto 1 steht 250 uu neben dem Ball, ohne ihn zu beruehren.
	Sim.DebugSetCar(1, FVector(0.f, 250.f, BFConfig::CarRestOffset), 180.f, 33.f);
	FBFInput In;
	In.Throttle = 1.f;
	int32 Hits = 0;
	int32 Slot1Hits = 0;
	for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt); ++i)
	{
		for (const FMatchEvent& E : StepSim(Sim, In))
		{
			if (E.Type == TEXT("hit")) { ++Hits; if (E.Slot == 1) ++Slot1Hits; }
		}
	}
	AddInfo(FString::Printf(TEXT("BallHit-Exklusivitaet: Hits=%d, davon Slot1=%d"), Hits, Slot1Hits));
	TestTrue(TEXT("Mindestens ein BallHit"), Hits >= 1);
	TestTrue(TEXT("Kein BallHit vom danebenstehenden Auto 1"), Slot1Hits == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimBallHitNoContactNoHit, TEXT("Blechfussball.Match.BallHitNoContactNoHit"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimBallHitNoContactNoHit::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	Sim.DebugSetCar(0, FVector(200.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
	Sim.DebugSetCar(1, FVector(-2000.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f);
	// Ball faellt 200 uu neben das geparkte Auto 0 - kein Kontakt.
	Sim.DebugSetBall(FVector(200.f, 200.f, 1000.f), FVector::ZeroVector);
	int32 Hits = 0;
	for (int32 i = 0; i < FMath::RoundToInt(1.5f / Dt); ++i)
	{
		for (const FMatchEvent& E : StepSim(Sim, FBFInput())) if (E.Type == TEXT("hit")) ++Hits;
	}
	AddInfo(FString::Printf(TEXT("BallHit ohne Kontakt: Hits=%d, Ball=(%.1f, %.1f, %.1f)"), Hits, Sim.Ball.Pos.X, Sim.Ball.Pos.Y, Sim.Ball.Pos.Z));
	TestTrue(TEXT("Kein BallHit ohne Kontakt"), Hits == 0);
	return true;
}

// P7a-5 (zweiter Teil): Zwei harte Treffer im Abstand zaehlen beide (ShotCooldown-Decay).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimTwoShotsCounted, TEXT("Blechfussball.Match.TwoShotsCounted"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimTwoShotsCounted::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	auto DoSupersonicHit = [&](bool& bHit)
	{
		bHit = false;
		Sim.DebugSetCar(0, FVector(-4000.f, 0.f, BFConfig::CarRestOffset), 0.f, 100.f);
		Sim.DebugSetCar(1, FVector(0.f, 2000.f, BFConfig::CarRestOffset), 0.f, 33.f);
		// Ball waehrend der Beschleunigung weit aus der Fahrbahn parken,
		// sonst trifft das Auto ihn und loest eine Torpause aus.
		Sim.DebugSetBall(FVector(0.f, 3500.f, BFConfig::BallRadius + 2.f), FVector::ZeroVector);
		FBFInput In;
		In.Throttle = 1.f; In.Boost = true;
		// Bis ueber 2200 uu/s beschleunigen (supersonisch). Laeuft auch
		// durch eine etwaige Torpause/Countdown danach weiter.
		for (int32 i = 0; i < FMath::RoundToInt(12.f / Dt); ++i)
		{
			StepSim(Sim, In);
			if (Sim.State == EBFMatchState::Playing && Sim.Cars[0].Speed() >= 2200.f) break;
		}
		// Ball 300 uu vor das Auto setzen und treffen lassen.
		Sim.DebugSetBall(FVector(Sim.Cars[0].Pos.X + 300.f, 0.f, BFConfig::BallRadius + 2.f), FVector::ZeroVector);
		for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt) && !bHit; ++i)
		{
			for (const FMatchEvent& E : StepSim(Sim, In)) if (E.Type == TEXT("hit") && E.Slot == 0) bHit = true;
		}
		// P7a-5: Ball sofort aus der Torbahn parken, damit der Treffer kein
		// Tor und keine zwischengeschaltete Torpause ausloest (Shots == 2
		// ohne Torpause, nur durch Cooldown-Decay > 0.6 s).
		Sim.DebugSetBall(FVector(0.f, 3500.f, BFConfig::BallRadius + 2.f), FVector::ZeroVector);
		return Sim.Cars[0].Speed();
	};
	bool Hit1 = false;
	const float Speed1 = DoSupersonicHit(Hit1);
	AddInfo(FString::Printf(TEXT("Shot 1: Treffer=%d, Tempo=%.1f, Shots=%d"), Hit1 ? 1 : 0, Speed1, Sim.Cars[0].Shots));
	TestTrue(TEXT("Erster supersonischer Treffer"), Hit1);
	TestTrue(TEXT("Erster Schuss gezaehlt"), Sim.Cars[0].Shots >= 1);
	// Abstand > ShotCooldown (0.6 s), damit der Decay greifen muss.
	WaitSim(Sim, 1.0f);
	// Kein Tor zwischen den Treffern: der Ball wurde nach Treffer 1 geparkt.
	TestTrue(TEXT("Kein Tor/Torpause zwischen den Treffern"), Sim.State == EBFMatchState::Playing);
	const int32 ShotsBeforeSecond = Sim.Cars[0].Shots;
	bool Hit2 = false;
	const float Speed2 = DoSupersonicHit(Hit2);
	AddInfo(FString::Printf(TEXT("Shot 2: Treffer=%d, Tempo=%.1f, Shots vor=%d nach=%d"), Hit2 ? 1 : 0, Speed2, ShotsBeforeSecond, Sim.Cars[0].Shots));
	TestTrue(TEXT("Zweiter supersonischer Treffer"), Hit2);
	TestTrue(TEXT("Zweiter Schuss gezaehlt (Cooldown abgebaut)"), Sim.Cars[0].Shots == ShotsBeforeSecond + 1);
	return true;
}

// P7a-5 (erster Teil): Demolition waehrend der Torpause wird gewertet,
// das Opfer ist am naechsten Anstoss wieder aktiv.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimDemolitionDuringGoalPause, TEXT("Blechfussball.Match.DemolitionDuringGoalPause"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimDemolitionDuringGoalPause::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	Sim.DebugSetCar(0, FVector(-4000.f, 0.f, BFConfig::CarRestOffset), 0.f, 100.f);
	Sim.DebugSetCar(1, FVector(0.f, 0.f, BFConfig::CarRestOffset), 180.f, 33.f);
	FBFInput In;
	In.Throttle = 1.f; In.Boost = true;
	// Supersonisch bis knapp vor das Opfer beschleunigen.
	for (int32 i = 0; i < FMath::RoundToInt(6.f / Dt) && Sim.Cars[0].Pos.X < -500.f; ++i) StepSim(Sim, In);
	AddInfo(FString::Printf(TEXT("Demo-Pause: Angreifer X=%.1f Tempo=%.1f"), Sim.Cars[0].Pos.X, Sim.Cars[0].Speed()));
	TestTrue(TEXT("Angreifer supersonisch (> 2200)"), Sim.Cars[0].Speed() > 2200.f);
	// Tor schiessen: Ball ueber die Linie, bevor der Angreifer das Opfer erreicht.
	Sim.DebugSetBall(FVector(4800.f, 0.f, BFConfig::BallRadius), FVector(4000.f, 0.f, 0.f));
	for (int32 i = 0; i < 40 && Sim.State != EBFMatchState::GoalPause; ++i) StepSim(Sim, In);
	TestTrue(TEXT("Torpause erreicht"), Sim.State == EBFMatchState::GoalPause);
	bool bSawInactive = false;
	int32 DemoEvents = 0;
	for (int32 i = 0; i < FMath::RoundToInt(4.f / Dt) && Sim.State == EBFMatchState::GoalPause; ++i)
	{
		for (const FMatchEvent& E : StepSim(Sim, FBFInput())) if (E.Type == TEXT("demolition")) ++DemoEvents;
		if (!Sim.Cars[1].Active && Sim.Cars[1].RespawnTimer > 0.f) bSawInactive = true;
	}
	AddInfo(FString::Printf(TEXT("Demo-Pause: DemoEvents=%d, Opfer inaktiv gesehen=%d, State=%d"), DemoEvents, bSawInactive ? 1 : 0, (int32)Sim.State));
	TestTrue(TEXT("Demolition waehrend der Torpause gewertet"), DemoEvents >= 1 || bSawInactive);
	TestTrue(TEXT("Opfer waehrend der Pause inaktiv mit RespawnTimer"), bSawInactive);
	// Torpause durchlaufen: am Anstoss ist das Opfer wieder aktiv.
	for (int32 i = 0; i < FMath::RoundToInt(4.f / Dt) && Sim.State == EBFMatchState::GoalPause; ++i) StepSim(Sim, FBFInput());
	TestTrue(TEXT("Nach der Torpause: Countdown"), Sim.State == EBFMatchState::Countdown);
	TestTrue(TEXT("Opfer am Anstoss wieder aktiv"), Sim.Cars[1].Active && Sim.Cars[1].RespawnTimer <= 0.f);
	return true;
}

// P7a-9: 2v2 und 4v4 Aufbau (Anzahl, Teams, Anstosspositionen, Adapter).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimTeamSizes, TEXT("Blechfussball.Match.TeamSizes"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimTeamSizes::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	for (int32 TeamSize : {1, 2, 3, 4}) // P11-6: Kickoff 1v1 bis 4v4
	{
		FBFSim Sim;
		SetupSim(Sim, TeamSize);
		TestTrue(FString::Printf(TEXT("TeamSize %d: %d Autos im Sim"), TeamSize, TeamSize * 2), Sim.Cars.Num() == TeamSize * 2);
		TestTrue(FString::Printf(TEXT("TeamSize %d: %d Autos im Adapter"), TeamSize, TeamSize * 2), Sim.PhysicsCarCount() == TeamSize * 2);
		bool bOk = true;
		TArray<FVector> Seen;
		for (const FSimCar& C : Sim.Cars)
		{
			if (C.Team != Sim.TeamOf(C.Slot)) bOk = false;
			FVector Expected; float Yaw;
			FBFSim::KickoffPosition(TeamSize, C.Slot, Expected, Yaw);
			if ((C.Pos - Expected).Size() > 1.f || FMath::Abs(C.YawDeg - Yaw) > 1.f) bOk = false;
			for (const FVector& Other : Seen) if ((Other - C.Pos).Size() <= 1.f) bOk = false;
			Seen.Add(C.Pos);
		}
		TestTrue(FString::Printf(TEXT("TeamSize %d: Teams, Anstosspositionen, verschieden"), TeamSize), bOk);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimRespawnAfterDemolition, TEXT("Blechfussball.Match.RespawnAfterDemolition"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimRespawnAfterDemolition::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	Sim.DebugSetCar(0, FVector(-4000.f, 0.f, BFConfig::CarRestOffset), 0.f, 100.f);
	Sim.DebugSetCar(1, FVector(0.f, 0.f, BFConfig::CarRestOffset), 180.f, 33.f);
	FBFInput In;
	In.Throttle = 1.f; In.Boost = true;
	bool bDemo = false;
	for (int32 i = 0; i < FMath::RoundToInt(8.f / Dt) && !bDemo; ++i)
	{
		for (const FMatchEvent& E : StepSim(Sim, In)) if (E.Type == TEXT("demolition") && E.Victim == 1) bDemo = true;
	}
	TestTrue(TEXT("Demolition des Opfers (Slot 1)"), bDemo);
	TestTrue(TEXT("Opfer inaktiv"), !Sim.Cars[1].Active);
	AddInfo(FString::Printf(TEXT("Respawn: Timer=%.2f (Soll ~3.0)"), Sim.Cars[1].RespawnTimer));
	TestTrue(TEXT("RespawnTimer ~3 s"), Sim.Cars[1].RespawnTimer > 2.5f);
	bool bRespawnEvent = false;
	for (int32 i = 0; i < FMath::RoundToInt(3.5f / Dt) && !Sim.Cars[1].Active; ++i)
	{
		for (const FMatchEvent& E : StepSim(Sim, FBFInput())) if (E.Type == TEXT("respawn") && E.Slot == 1) bRespawnEvent = true;
	}
	TestTrue(TEXT("Respawn-Ereignis nach ~3 s"), bRespawnEvent);
	TestTrue(TEXT("Opfer wieder aktiv"), Sim.Cars[1].Active && Sim.Cars[1].RespawnTimer <= 0.f);
	return true;
}

// Issue #2: Zerstörung (Demolition) ist optional (Modus-Wahl). Mit AUS stoesst
// ein supersonischer Treffer nur an (kein demolition-Ereignis, Opfer aktiv),
// mit AN wird zerstoert. Geprueft fuer RocketSim (DemoMode) und Legacy (Flag).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimDemolitionToggle, TEXT("Blechfussball.Match.DemolitionToggle"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimDemolitionToggle::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	auto RunCase = [](EBFPhysBackend Backend, bool bEnabled, bool& bOutDemoed, bool& bOutVictimActive, bool& bOutBackendOk)
	{
		SetBFPhysicsBackend(Backend);
		FBFSim Sim;
		Sim.SetDemolitionEnabled(bEnabled);
		InitSim(Sim);
		bOutBackendOk = Sim.bUseRocketSim == (Backend == EBFPhysBackend::RocketSim);
		Sim.DebugSetCar(0, FVector(-4000.f, 0.f, BFConfig::CarRestOffset), 0.f, 100.f);
		Sim.DebugSetCar(1, FVector(0.f, 0.f, BFConfig::CarRestOffset), 180.f, 33.f);
		FBFInput In;
		In.Throttle = 1.f; In.Boost = true;
		bOutDemoed = false;
		for (int32 i = 0; i < FMath::RoundToInt(8.f / Dt) && !bOutDemoed; ++i)
			for (const FMatchEvent& E : StepSim(Sim, In))
				if (E.Type == TEXT("demolition") && E.Victim == 1) bOutDemoed = true;
		bOutVictimActive = Sim.Cars[1].Active;
	};
	bool bDemoOn = false, bActiveOn = true, bBackendOn = false;
	RunCase(EBFPhysBackend::RocketSim, true, bDemoOn, bActiveOn, bBackendOn);
	TestTrue(TEXT("RocketSim-Backend aktiv"), bBackendOn);
	TestTrue(TEXT("RocketSim, Zerstörung AN: Opfer zerstoert"), bDemoOn && !bActiveOn);
	bool bDemoOff = true, bActiveOff = false, bBackendOff = false;
	RunCase(EBFPhysBackend::RocketSim, false, bDemoOff, bActiveOff, bBackendOff);
	TestTrue(TEXT("RocketSim-Backend aktiv (AUS)"), bBackendOff);
	TestTrue(TEXT("RocketSim, Zerstörung AUS: keine Demolition"), !bDemoOff);
	TestTrue(TEXT("RocketSim, Zerstörung AUS: Opfer bleibt aktiv"), bActiveOff);
	bool bLegacyDemoOn = false, bLegacyActiveOn = true, bLegacyBackendOn = false;
	RunCase(EBFPhysBackend::Legacy, true, bLegacyDemoOn, bLegacyActiveOn, bLegacyBackendOn);
	TestTrue(TEXT("Legacy-Backend aktiv"), bLegacyBackendOn);
	TestTrue(TEXT("Legacy, Zerstörung AN: Opfer zerstoert"), bLegacyDemoOn && !bLegacyActiveOn);
	bool bLegacyDemoOff = true, bLegacyActiveOff = false, bLegacyBackendOff = false;
	RunCase(EBFPhysBackend::Legacy, false, bLegacyDemoOff, bLegacyActiveOff, bLegacyBackendOff);
	TestTrue(TEXT("Legacy, Zerstörung AUS: keine Demolition"), !bLegacyDemoOff);
	TestTrue(TEXT("Legacy, Zerstörung AUS: Opfer bleibt aktiv"), bLegacyActiveOff);
	SetBFPhysicsBackend(EBFPhysBackend::Legacy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimOvertimeOnTie, TEXT("Blechfussball.Match.OvertimeOnTie"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimOvertimeOnTie::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.Score[0] = 1; Sim.Score[1] = 1; Sim.TimeLeft = 0.2f;
		bool bOvertimeEvent = false;
		for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt) && !Sim.Overtime; ++i)
			for (const FMatchEvent& E : StepSim(Sim, FBFInput())) if (E.Type == TEXT("overtime")) bOvertimeEvent = true;
		TestTrue(TEXT("Unentschieden bei Ablauf: Overtime"), Sim.Overtime);
		TestTrue(TEXT("Overtime-Ereignis"), bOvertimeEvent);
		TestTrue(TEXT("Overtime: Countdown"), Sim.State == EBFMatchState::Countdown);
	}
	{
		FBFSim Sim;
		InitSim(Sim);
		Sim.Score[0] = 2; Sim.Score[1] = 1; Sim.TimeLeft = 0.2f;
		for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt) && Sim.State != EBFMatchState::Ended; ++i) StepSim(Sim, FBFInput());
		TestTrue(TEXT("Nicht unentschieden: Ended"), Sim.State == EBFMatchState::Ended);
		TestTrue(TEXT("Sieger Blau"), Sim.Winner == 0);
	}
	return true;
}

// P7a-9: Alle 34 Pads im Sim zugeordnet (Position + Groesse, 6 gross zuerst).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimPadsAssignment, TEXT("Blechfussball.Match.PadsAssignment"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimPadsAssignment::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	FBFSim Sim;
	InitSim(Sim);
	TestTrue(TEXT("34 Pads"), Sim.Pads.Num() == 34);
	// P13: Basiswerte (ArenaHorizontalScale 1,0; BFConfig::BoostPadDefs).
	const float Big[][2] = {{-4096.f,-3072.f},{-4096.f,3072.f},{0.f,-3584.f},{0.f,3584.f},{4096.f,-3072.f},{4096.f,3072.f}};
	const float Small[][2] = {
		{-4240.f,0.f},{-4184.f,-1792.f},{-4184.f,1792.f},{-3308.f,-940.f},{-3308.f,940.f},{-2816.f,0.f},
		{-2484.f,-3584.f},{-2484.f,3584.f},{-2300.f,-1788.f},{-2300.f,1788.f},{-1036.f,-2048.f},{-1036.f,2048.f},
		{-1024.f,0.f},{0.f,-1024.f},{0.f,1024.f},{1024.f,0.f},{1036.f,-2048.f},{1036.f,2048.f},
		{2300.f,-1788.f},{2300.f,1788.f},{2484.f,-3584.f},{2484.f,3584.f},{2816.f,0.f},{3308.f,-940.f},{3308.f,940.f},
		{4184.f,-1792.f},{4184.f,1792.f},{4240.f,0.f}
	};
	bool bOk = true;
	for (int32 i = 0; i < 6 && Sim.Pads.IsValidIndex(i); ++i)
		if (!Sim.Pads[i].Big || FMath::Abs(Sim.Pads[i].Pos.X - Big[i][0]) > 0.01f || FMath::Abs(Sim.Pads[i].Pos.Y - Big[i][1]) > 0.01f || !Sim.Pads[i].Active) bOk = false;
	for (int32 i = 0; i < 28 && Sim.Pads.IsValidIndex(6 + i); ++i)
		if (Sim.Pads[6 + i].Big || FMath::Abs(Sim.Pads[6 + i].Pos.X - Small[i][0]) > 0.01f || FMath::Abs(Sim.Pads[6 + i].Pos.Y - Small[i][1]) > 0.01f || !Sim.Pads[6 + i].Active) bOk = false;
	TestTrue(TEXT("6 grosse + 28 kleine Pads an Sollpositionen"), bOk);
	// P7a-5: Adapter-Liste (QueryAdapterPads) gegen Sim-Pads abgleichen:
	// 34 Eintraege, jedes Sim-Pad findet ein Adapter-Pad innerhalb 5 uu
	// (XY) mit gleichem Big-Flag; genau 6 grosse.
	TArray<FVector> AdapterPos;
	TArray<bool> AdapterBig;
	const bool bQueryOk = Sim.QueryAdapterPads(AdapterPos, AdapterBig);
	AddInfo(FString::Printf(TEXT("PadsAssignment: Adapter QueryOk=%d Eintraege=%d"), bQueryOk ? 1 : 0, AdapterPos.Num()));
	TestTrue(TEXT("Adapter liefert 34 Pads"), bQueryOk && AdapterPos.Num() == 34 && AdapterBig.Num() == 34);
	int32 AdapterBigCount = 0;
	for (bool IsBig : AdapterBig) if (IsBig) ++AdapterBigCount;
	TestTrue(TEXT("Adapter: genau 6 grosse Pads"), AdapterBigCount == 6);
	bool bAdapterOk = AdapterPos.Num() == 34;
	for (const FSimPad& P : Sim.Pads)
	{
		bool bFound = false;
		for (int32 i = 0; i < AdapterPos.Num(); ++i)
			if (FVector(AdapterPos[i].X - P.Pos.X, AdapterPos[i].Y - P.Pos.Y, 0.f).Size() <= 5.f && AdapterBig[i] == P.Big) { bFound = true; break; }
		if (!bFound) bAdapterOk = false;
	}
	TestTrue(TEXT("Jedes Sim-Pad im Adapter (<=5 uu, Big-Flag)"), bAdapterOk);
	return true;
}

// P7a-9: Match-Lauf mit 1/60-Schritten (GameMode-Tick) wie mit 1/120.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchRocketSimStep60Hz, TEXT("Blechfussball.Match.Step60Hz"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchRocketSimStep60Hz::RunTest(const FString& Parameters)
{
	RocketGuard Guard;
	const float Dt60 = 1.f / 60.f;
	FBFSim Sim60;
	InitSim(Sim60);
	const FVector Start60 = Sim60.Cars[0].Pos;
	FBFInput In;
	In.Throttle = 1.f;
	for (int32 i = 0; i < FMath::RoundToInt(2.f / Dt60); ++i) Sim60.Step(Dt60, MakeInputs(In));
	FBFSim Sim120;
	InitSim(Sim120);
	for (int32 i = 0; i < FMath::RoundToInt(2.f / Dt); ++i) StepSim(Sim120, In);
	AddInfo(FString::Printf(TEXT("1/60: Pos=(%.1f, %.1f) Tempo=%.1f | 1/120: Pos=(%.1f, %.1f) Tempo=%.1f"),
		Sim60.Cars[0].Pos.X, Sim60.Cars[0].Pos.Y, Sim60.Cars[0].Speed(),
		Sim120.Cars[0].Pos.X, Sim120.Cars[0].Pos.Y, Sim120.Cars[0].Speed()));
	TestTrue(TEXT("1/60: Auto faehrt > 900 uu/s"), Sim60.Cars[0].Speed() > 900.f);
	TestTrue(TEXT("1/60: Auto bewegt sich > 500 uu"), (Sim60.Cars[0].Pos - Start60).Size() > 500.f);
	TestTrue(TEXT("1/60 und 1/120 weichen nicht stark ab"), (Sim60.Cars[0].Pos - Sim120.Cars[0].Pos).Size() < 60.f && FMath::Abs(Sim60.Cars[0].Speed() - Sim120.Cars[0].Speed()) < 60.f);
	TestTrue(TEXT("Ball-Zaehle bleibt endlich"), !FMath::IsNaN(Sim60.Ball.Pos.X) && !FMath::IsNaN(Sim60.Ball.Pos.Y) && !FMath::IsNaN(Sim60.Ball.Pos.Z));
	return true;
}

// P7b-7a: Adapter liefert Quat + AngVel (Luftsteuerung erzeugt Winkelgeschwindigkeit).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchOrientationAdapterDeliversQuat, TEXT("Blechfussball.Match.OrientationAdapterDeliversQuat"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchOrientationAdapterDeliversQuat::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), Phys.Init(Err) && Phys.AddCar(0, 0))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	FBFPhysCarState S;
	S.Slot = 0; S.Team = 0; S.Pos = FVector(0.f, -2000.f, 400.f); S.Rot = FQuat::Identity;
	S.Vel = FVector::ZeroVector; S.AngVel = FVector::ZeroVector; S.Boost = 33.f;
	if (!TestTrue(TEXT("Auto in Luft platziert"), Phys.SetCarState(0, S))) return false;
	FBFPhysCarState Before;
	if (!TestTrue(TEXT("Zustand vor Luftsteuerung"), Phys.GetCarState(0, Before))) return false;
	FBFInput In;
	In.Pitch = 1.f; In.Yaw = 1.f; In.Roll = 1.f;
	Phys.SetCarInput(0, In);
	for (int32 i = 0; i < FMath::RoundToInt(0.3f * 120.f); ++i) Phys.Step(1.f / 120.f);
	FBFPhysCarState After;
	if (!TestTrue(TEXT("Zustand nach Luftsteuerung"), Phys.GetCarState(0, After))) return false;
	AddInfo(FString::Printf(TEXT("Adapter AngVel=(%.2f, %.2f, %.2f) |AngVel|=%.2f Rot-W=%.3f"),
		After.AngVel.X, After.AngVel.Y, After.AngVel.Z, After.AngVel.Size(), After.Rot.W));
	TestTrue(TEXT("AngVel nach Luftsteuerung endlich"), !FMath::IsNaN(After.AngVel.X) && !FMath::IsNaN(After.AngVel.Y) && !FMath::IsNaN(After.AngVel.Z));
	TestTrue(TEXT("AngVel nach Luftsteuerung > 0.1 rad/s"), After.AngVel.Size() > 0.1f);
	TestTrue(TEXT("Rot normalisiert"), FMath::Abs(After.Rot.Size() - 1.f) < 0.01f);
	TestTrue(TEXT("Rot hat sich von Startzustand bewegt"), (After.Rot.RotateVector(FVector(1.f, 0.f, 0.f)) - Before.Rot.RotateVector(FVector(1.f, 0.f, 0.f))).Size() > 0.05f || (After.Rot.RotateVector(FVector(0.f, 1.f, 0.f)) - Before.Rot.RotateVector(FVector(0.f, 1.f, 0.f))).Size() > 0.05f);
	FBFPhysBallState B;
	if (TestTrue(TEXT("Ballzustand lesbar"), Phys.GetBallState(B)))
	{
		TestTrue(TEXT("Ball-Rot normalisiert"), FMath::Abs(B.Rot.Size() - 1.f) < 0.01f);
		TestTrue(TEXT("Ball-AngVel endlich"), !FMath::IsNaN(B.AngVel.X) && !FMath::IsNaN(B.AngVel.Y) && !FMath::IsNaN(B.AngVel.Z));
	}
	return true;
}

// P7b-7b: Legacy- und RocketSim-Zweig fuellen Rot konsistent (Yaw/Pitch/Roll abgeleitet).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchOrientationLegacyAndRocketSim, TEXT("Blechfussball.Match.OrientationLegacyAndRocketSim"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchOrientationLegacyAndRocketSim::RunTest(const FString& Parameters)
{
	// Legacy: DebugSetCar mit Quat -> Yaw/Pitch/Roll abgeleitet.
	{
		SetBFPhysicsBackend(EBFPhysBackend::Legacy);
		FBFSim Sim;
		SetupSim(Sim, 1);
		const FQuat InRot = FQuat(FRotator(30.f, 45.f, -20.f));
		Sim.DebugSetCar(0, FVector(0.f, 0.f, 300.f), 0.f, 33.f, InRot, FVector(1.f, -2.f, 0.5f), true);
		const FSimCar& C = Sim.Cars[0];
		TestTrue(TEXT("Legacy: Rot uebernommen (Basis X)"), (C.Rot.RotateVector(FVector(1.f, 0.f, 0.f)) - InRot.RotateVector(FVector(1.f, 0.f, 0.f))).Size() < 1e-4f);
		TestTrue(TEXT("Legacy: AngVel uebernommen"), (C.AngVel - FVector(1.f, -2.f, 0.5f)).Size() < 1e-4f);
		const FVector Fwd = InRot.RotateVector(FVector(1.f, 0.f, 0.f));
		TestTrue(TEXT("Legacy: YawDeg aus Rot"), FMath::Abs(C.YawDeg - FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X))) < 1.f);
		TestTrue(TEXT("Legacy: PitchVis aus Rot"), FMath::Abs(C.PitchVis - FMath::Clamp(Fwd.Z, -0.9f, 0.9f)) < 1e-4f);
		// Luft: StepCar setzt AngVel aus Luftsteuerung und leitet Rot daraus ab.
		FBFInput In;
		In.Throttle = 1.f; In.Steer = 1.f; In.AirRoll = 1.f; In.Pitch = 1.f; In.Yaw = 1.f; In.Roll = 1.f;
		StepSim(Sim, In);
		TestTrue(TEXT("Legacy: AngVel in Luft aus Steuerung"), Sim.Cars[0].AngVel.Size() > 0.1f);
		TestTrue(TEXT("Legacy: Rot normalisiert nach Step"), FMath::Abs(Sim.Cars[0].Rot.Size() - 1.f) < 0.01f);
	}
	// RocketSim: nach 1 s Fahrt Rot/Yaw/Pitch/Roll konsistent.
	{
		RocketGuard Guard;
		FBFSim Sim;
		InitSim(Sim);
		FBFInput In;
		In.Throttle = 1.f;
		for (int32 i = 0; i < FMath::RoundToInt(1.f / Dt); ++i) StepSim(Sim, In);
		const FSimCar& C = Sim.Cars[0];
		const FVector Fwd = C.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
		TestTrue(TEXT("RocketSim: Rot normalisiert"), FMath::Abs(C.Rot.Size() - 1.f) < 0.01f);
		TestTrue(TEXT("RocketSim: AngVel endlich"), !FMath::IsNaN(C.AngVel.X) && !FMath::IsNaN(C.AngVel.Y) && !FMath::IsNaN(C.AngVel.Z));
		TestTrue(TEXT("RocketSim: YawDeg aus Rot"), FMath::Abs(C.YawDeg - FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X))) < 1.f);
		TestTrue(TEXT("RocketSim: PitchVis aus Rot"), FMath::Abs(C.PitchVis - FMath::Clamp(Fwd.Z, -0.9f, 0.9f)) < 1e-3f);
		TestTrue(TEXT("RocketSim: RollVis aus Rot"), FMath::Abs(C.RollVis - FMath::Clamp(-C.Rot.RotateVector(FVector(0.f, 1.f, 0.f)).Z, -1.2f, 1.2f)) < 1e-3f);
	}
	return true;
}

// P7b-7c: Rot-Roundtrip BF<->RS ueber Adapter (Auto + Ball, inkl. AngVel).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchOrientationRoundtrip, TEXT("Blechfussball.Match.OrientationRoundtrip"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchOrientationRoundtrip::RunTest(const FString& Parameters)
{
	FBFPhysicsRocketSim Phys;
	FString Err;
	if (!TestTrue(TEXT("Init + AddCar"), Phys.Init(Err) && Phys.AddCar(0, 0))) { AddInfo(TEXT("Init-Fehler: ") + Err); return false; }
	FBFPhysCarState In;
	In.Slot = 0; In.Team = 0; In.Pos = FVector(1000.f, -2000.f, 50.f);
	In.Rot = FQuat(FRotator(25.f, -40.f, 15.f)); In.Vel = FVector(300.f, -400.f, 100.f);
	In.AngVel = FVector(1.5f, -2.5f, 0.75f); In.Boost = 42.f;
	if (!TestTrue(TEXT("SetCarState"), Phys.SetCarState(0, In))) return false;
	FBFPhysCarState Out;
	if (!TestTrue(TEXT("GetCarState"), Phys.GetCarState(0, Out))) return false;
	for (const FVector Axis : { FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f) })
		TestTrue(TEXT("Car Basis uebereinstimmend"), (Out.Rot.RotateVector(Axis) - In.Rot.RotateVector(Axis)).Size() <= 1e-3f);
	TestTrue(TEXT("Car AngVel Roundtrip +-0.1"), (Out.AngVel - In.AngVel).Size() <= 0.1f);
	FBFPhysBallState BallIn;
	BallIn.Pos = FVector(-1234.f, 2345.f, 93.f); BallIn.Rot = FQuat(FRotator(-15.f, 80.f, -25.f));
	BallIn.Vel = FVector(-1000.f, 500.f, -250.f); BallIn.AngVel = FVector(0.5f, 0.25f, -1.f);
	if (!TestTrue(TEXT("SetBallState"), Phys.SetBallState(BallIn))) return false;
	FBFPhysBallState BallOut;
	if (!TestTrue(TEXT("GetBallState"), Phys.GetBallState(BallOut))) return false;
	for (const FVector Axis : { FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f) })
		TestTrue(TEXT("Ball Basis uebereinstimmend"), (BallOut.Rot.RotateVector(Axis) - BallIn.Rot.RotateVector(Axis)).Size() <= 1e-3f);
	TestTrue(TEXT("Ball AngVel Roundtrip +-0.1"), (BallOut.AngVel - BallIn.AngVel).Size() <= 0.1f);
	return true;
}

// P7b-7d: Kamera-Yaw (horizontal) aus Quat konstant unter Pitch/Roll.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchCameraYawFromQuat, TEXT("Blechfussball.Match.CameraYawFromQuat"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchCameraYawFromQuat::RunTest(const FString& Parameters)
{
	bool bOk = true;
	// Fund 1: auch jenseits der Senkrechten (Pitch ±120°) bleibt
	// Heading 33° - Kamera-Helper (Hold-Last) und SyncDerivedFromRot
	// (Euler-Yaw mit cos(Pitch)-Korrektur). Bei exakt ±90° (Gimbal-Lock)
	// wird der bisherige Yaw gehalten, daher Vorkenntnis 33° seeden.
	for (float Pitch : { -120.f, -90.f, -40.f, 0.f, 40.f, 90.f, 120.f })
		for (float Roll : { -40.f, 0.f, 40.f })
		{
			const FQuat Rot = FQuat(FRotator(Pitch, 33.f, Roll));
			if (FMath::Abs(BFHeadingYawDeg(Rot, 33.f) - 33.f) > 1.f) bOk = false;
			FSimCar C;
			C.Rot = Rot;
			C.YawDeg = 33.f; // Kontinuität bei ±90°
			C.SyncDerivedFromRot();
			if (FMath::Abs(C.YawDeg - 33.f) > 1.f) bOk = false;
		}
	TestTrue(TEXT("Yaw aus Quat konstant unter Pitch ±120°/Roll (Heading + SyncDerived)"), bOk);
	// Fund 3: DebugSetCar mit explizit gesetztem 3°-Yaw-Quat liefert YawDeg ≈ 3.
	{
		SetBFPhysicsBackend(EBFPhysBackend::Legacy);
		FBFSim Sim;
		SetupSim(Sim, 1);
		Sim.DebugSetCar(0, FVector(0.f, 0.f, BFConfig::CarRestOffset), 0.f, 33.f, FQuat(FRotator(0.f, 3.f, 0.f)), FVector::ZeroVector, true);
		TestTrue(TEXT("DebugSetCar: 3°-Yaw-Quat -> YawDeg ≈ 3"), FMath::Abs(Sim.Cars[0].YawDeg - 3.f) < 0.5f);
		// Ohne bHasRot bleibt YawDeg-Argument maßgeblich.
		Sim.DebugSetCar(0, FVector(0.f, 0.f, BFConfig::CarRestOffset), 42.f, 33.f, FQuat(FRotator(0.f, 3.f, 0.f)), FVector::ZeroVector, false);
		TestTrue(TEXT("DebugSetCar: ohne bHasRot YawDeg-Argument"), FMath::Abs(Sim.Cars[0].YawDeg - 42.f) < 0.5f);
	}
	return true;
}

// P7b-7e: Ball-Rotation wird aus AngVel integriert (Legacy).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMatchBallRotationIntegration, TEXT("Blechfussball.Match.BallRotationIntegration"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFMatchBallRotationIntegration::RunTest(const FString& Parameters)
{
	SetBFPhysicsBackend(EBFPhysBackend::Legacy);
	FBFSim Sim;
	SetupSim(Sim, 1);
	Sim.DebugSetBall(FVector(0.f, 0.f, BFConfig::BallRadius + 2.f), FVector(500.f, 0.f, 0.f));
	WaitSim(Sim, 0.5f);
	AddInfo(FString::Printf(TEXT("Ball: AngVel=(%.2f, %.2f, %.2f) Rot-W=%.3f"), Sim.Ball.AngVel.X, Sim.Ball.AngVel.Y, Sim.Ball.AngVel.Z, Sim.Ball.Rot.W));
	TestTrue(TEXT("Ball AngVel am Boden aus Rollen"), Sim.Ball.AngVel.Size() > 1.f);
	TestTrue(TEXT("Ball Rot hat sich durch AngVel gedreht"), FMath::Abs(Sim.Ball.Rot.W - 1.f) > 0.01f || FMath::Abs(Sim.Ball.Rot.X) > 0.01f || FMath::Abs(Sim.Ball.Rot.Y) > 0.01f || FMath::Abs(Sim.Ball.Rot.Z) > 0.01f);
	TestTrue(TEXT("Ball Rot normalisiert"), FMath::Abs(Sim.Ball.Rot.Size() - 1.f) < 0.01f);
	return true;
}
