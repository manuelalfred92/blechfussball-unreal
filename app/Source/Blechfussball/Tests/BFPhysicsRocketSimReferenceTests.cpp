// P10f - Festes Referenz-Replay: derselbe Arena-/Auto-/Ballzustand direkt
// ueber BFRS und ueber den Adapter FBFPhysicsRocketSim. Die Physik wird
// nicht geaendert; der Test misst nur die Integrationsaequivalenz
// (Adapter = direkter RS-Lauf mit identischem Zustand/Input-Zeitplan).
// Koordinaten: BF.X = RS.Y, BF.Y = -RS.X, BF.Z = RS.Z. Der direkte Lauf
// wird RS-Tick fuer RS-Tick (BFRS::Step(..., 1)) gesteuert, der Adapter
// mit Step(1/60) (zwei RS-Ticks je Aufruf); verglichen wird daher an
// jedem zweiten RS-Tick zeitpunktgleich in BF-Koordinaten.
// BallHit-Erkennung (100 uu/s, Vier-Schritt-Fenster) wird nicht mit dem
// physikalischen Kontakt gleichgesetzt: Der direkte Lauf meldet
// BallHitTick/BallHitPos ueber GetCarState, der Adapter nur BallHit-
// Ereignisse ueber ConsumeEvents(); beides wird getrennt protokolliert.
// Ballmasse 30 in beiden Laeufen: BFRS::SetBallMassScale(1.0) vor
// CreateArena und SetBFBallMassScale(1.0) vor Adapter-Init.
#include "../BFPhysicsRocketSim.h"
#include "../BFArenaGeometry.h"
#include "../BFDebug.h"
#include "../BFConfig.h"
#include "BFRocketSim.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Templates/Function.h"

namespace
{
	// --- BF <-> RS Vektor-Umrechnung (wie im Adapter) ---
	FVector RSToBFVec(const FVector& V) { return FVector(V.Y, -V.X, V.Z); }
	FVector BFToRSVec(const FVector& V) { return FVector(-V.Y, V.X, V.Z); }

	FQuat QuatFromBasis(const FVector& XAxis, const FVector& YAxis, const FVector& ZAxis)
	{
		const float m00 = XAxis.X, m01 = YAxis.X, m02 = ZAxis.X;
		const float m10 = XAxis.Y, m11 = YAxis.Y, m12 = ZAxis.Y;
		const float m20 = XAxis.Z, m21 = YAxis.Z, m22 = ZAxis.Z;
		const float Trace = m00 + m11 + m22;
		FQuat Q = FQuat::Identity;
		if (Trace > 0.f)
		{
			const float s = FMath::Sqrt(Trace + 1.f) * 2.f;
			Q.X = (m21 - m12) / s;
			Q.Y = (m02 - m20) / s;
			Q.Z = (m10 - m01) / s;
			Q.W = 0.25f * s;
		}
		else if (m00 > m11 && m00 > m22)
		{
			const float s = FMath::Sqrt(1.f + m00 - m11 - m22) * 2.f;
			Q.X = 0.25f * s;
			Q.Y = (m01 + m10) / s;
			Q.Z = (m02 + m20) / s;
			Q.W = (m21 - m12) / s;
		}
		else if (m11 > m22)
		{
			const float s = FMath::Sqrt(1.f + m11 - m00 - m22) * 2.f;
			Q.X = (m01 + m10) / s;
			Q.Y = 0.25f * s;
			Q.Z = (m12 + m21) / s;
			Q.W = (m02 - m20) / s;
		}
		else
		{
			const float s = FMath::Sqrt(1.f + m22 - m00 - m11) * 2.f;
			Q.X = (m02 + m20) / s;
			Q.Y = (m12 + m21) / s;
			Q.Z = 0.25f * s;
			Q.W = (m10 - m01) / s;
		}
		return Q.GetNormalized();
	}

	FQuat RSToBFQuat(const FQuat& Q)
	{
		return QuatFromBasis(
			RSToBFVec(Q.RotateVector(FVector(1.f, 0.f, 0.f))),
			RSToBFVec(Q.RotateVector(FVector(0.f, 1.f, 0.f))),
			RSToBFVec(Q.RotateVector(FVector(0.f, 0.f, 1.f))));
	}

	FQuat BFToRSQuat(const FQuat& Q)
	{
		return QuatFromBasis(
			BFToRSVec(Q.RotateVector(FVector(1.f, 0.f, 0.f))),
			BFToRSVec(Q.RotateVector(FVector(0.f, 1.f, 0.f))),
			BFToRSVec(Q.RotateVector(FVector(0.f, 0.f, 1.f))));
	}

	// BF-Eingabe -> RS-Input wie im Adapter: Pitch gespiegelt
	// (RS nickt mit pitch=+1 nach oben, BF Pitch +1 = Nase runter).
	void SetDirectInput(int32 Arena, int32 Car, const FBFInput& Input)
	{
		BFRS::SetCarInput(Arena, Car,
			FMath::Clamp(Input.Throttle, -1.f, 1.f), FMath::Clamp(Input.Steer, -1.f, 1.f),
			FMath::Clamp(-Input.Pitch, -1.f, 1.f), FMath::Clamp(Input.Yaw, -1.f, 1.f),
			FMath::Clamp(Input.Roll, -1.f, 1.f), Input.Jump, Input.Boost, Input.Drift);
	}

	// Technische Vergleichstoleranzen (P10_SPEC 4.1, keine RL-Werte).
	constexpr float PosTol = 0.01f;
	constexpr float VelTol = 0.01f;
	constexpr float AngVelTol = 0.001f;
	constexpr float QuatDotTol = 1e-5f; // |dot| >= 1 - 1e-5

	struct FFirstDivergence
	{
		bool bFound = false;
		int32 RsTick = -1; // RS-Tick (1/120 s) des ersten abweichenden Vergleichs
		FString Field;
		FString Direct;
		FString Adapter;
	};

	bool CheckVec(const FString& Field, const FVector& Direct, const FVector& Adapter, float Tol,
		int32 RsTick, FFirstDivergence& First, bool& bOk)
	{
		const float Diff = (Direct - Adapter).Size();
		if (Diff > Tol)
		{
			if (!First.bFound)
			{
				First.bFound = true;
				First.RsTick = RsTick;
				First.Field = Field;
				First.Direct = Direct.ToString();
				First.Adapter = Adapter.ToString();
			}
			bOk = false;
			return false;
		}
		return true;
	}

	bool CheckQuat(const FString& Field, const FQuat& Direct, const FQuat& Adapter,
		int32 RsTick, FFirstDivergence& First, bool& bOk)
	{
		const float Dot = FMath::Abs(Direct | Adapter);
		if (Dot < 1.f - QuatDotTol)
		{
			if (!First.bFound)
			{
				First.bFound = true;
				First.RsTick = RsTick;
				First.Field = Field + TEXT(" (Dot=") + FString::SanitizeFloat(Dot) + TEXT(")");
				First.Direct = Direct.ToString();
				First.Adapter = Adapter.ToString();
			}
			bOk = false;
			return false;
		}
		return true;
	}

	// Ein direkt erfasster Zustand in BF-Koordinaten.
	struct FBFState
	{
		FVector Pos = FVector::ZeroVector;
		FQuat Rot = FQuat::Identity;
		FVector Vel = FVector::ZeroVector;
		FVector AngVel = FVector::ZeroVector;
	};

	FBFState DirectCarToBF(const BFRS::FBFRSMappedCar& S)
	{
		FBFState Out;
		Out.Pos = RSToBFVec(S.Position);
		Out.Rot = RSToBFQuat(S.Rotation);
		Out.Vel = RSToBFVec(S.Velocity);
		Out.AngVel = RSToBFVec(S.AngularVelocity);
		return Out;
	}

	FBFState DirectBallToBF(const BFRS::FBFRSBall& S)
	{
		FBFState Out;
		Out.Pos = RSToBFVec(S.Position);
		Out.Rot = RSToBFQuat(S.Rotation);
		Out.Vel = RSToBFVec(S.Velocity);
		Out.AngVel = RSToBFVec(S.AngularVelocity);
		return Out;
	}

	FBFState AdapterCarToBF(const FBFPhysCarState& S)
	{
		return FBFState{ S.Pos, S.Rot, S.Vel, S.AngVel };
	}

	FBFState AdapterBallToBF(const FBFPhysBallState& S)
	{
		return FBFState{ S.Pos, S.Rot, S.Vel, S.AngVel };
	}

	void CompareStates(const FString& Prefix, const FBFState& Direct, const FBFState& Adapter,
		int32 RsTick, FFirstDivergence& First, bool& bOk)
	{
		CheckVec(Prefix + TEXT(".Pos"), Direct.Pos, Adapter.Pos, PosTol, RsTick, First, bOk);
		CheckVec(Prefix + TEXT(".Vel"), Direct.Vel, Adapter.Vel, VelTol, RsTick, First, bOk);
		CheckVec(Prefix + TEXT(".AngVel"), Direct.AngVel, Adapter.AngVel, AngVelTol, RsTick, First, bOk);
		CheckQuat(Prefix + TEXT(".Rot"), Direct.Rot, Adapter.Rot, RsTick, First, bOk);
	}

	FString MeshRoot()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
	}

	bool EnsureDirectArena(int32& OutArena, int32& OutCar, FString& OutError)
	{
		FString ExportError;
		if (!BFArenaGeometry::ExportRocketSimMesh(MeshRoot(), ExportError))
		{
			OutError = ExportError;
			return false;
		}
		if (!BFRS::Init(MeshRoot(), OutError)) return false;
		// Ballmasse 30 (Scale 1.0) VOR CreateArena, wie in den Roh-Tests.
		BFRS::SetBallMassScale(1.0f);
		BFRS::SetGravityScale(1.0f); // P11-5: RL-Referenz-Schwerkraft
		BFRS::SetHitboxMode(0); // P11-3: Referenzlauf = Octane (Standard ist jetzt 1)
		FString ArenaError;
		OutArena = BFRS::CreateArena(120.f, &ArenaError);
		if (OutArena < 0)
		{
			OutError = ArenaError;
			return false;
		}
		OutCar = BFRS::AddOctaneCar(OutArena, 0, 0);
		if (OutCar < 0)
		{
			BFRS::DestroyArena(OutArena);
			OutArena = -1;
			OutError = TEXT("AddOctaneCar fehlgeschlagen");
			return false;
		}
		return true;
	}

	bool EnsureAdapter(FBFPhysicsRocketSim& Phys, FString& OutError)
	{
		// Adapter-Init liest die globalen Skalierungen: Ballmasse 30 und
		// RL-Schwerkraft 1.0 festlegen. P11-3: Hitbox-Modus 0 (Octane) vor
		// AddCar, damit direkter und Adapter-Lauf dieselbe Hitbox haben;
		// danach Standard 1 wiederherstellen.
		SetBFBallMassScale(1.0f);
		SetBFGravityScale(1.0f);
		SetBFHitboxMode(0);
		BFRS::SetHitboxMode(0);
		const bool bOk = Phys.Init(OutError) && Phys.AddCar(0, 0);
		SetBFHitboxMode(BFConfig::HitboxModeDefault);
		BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
		return bOk;
	}

	void ReportDivergence(FAutomationTestBase& Test, const FString& TestName, const FFirstDivergence& First, bool bOk)
	{
		if (First.bFound)
		{
			Test.AddInfo(FString::Printf(TEXT("%s: erste Abweichung RS-Tick %d (%s) direkt=%s adapter=%s"),
				*TestName, First.RsTick, *First.Field, *First.Direct, *First.Adapter));
		}
		else
		{
			Test.AddInfo(FString::Printf(TEXT("%s: alle verglichenen Zustände innerhalb der Toleranzen (Pos<=%.3f Vel<=%.3f AngVel<=%.3f, Quat |dot|>=%.7f)"),
				*TestName, PosTol, VelTol, AngVelTol, 1.f - QuatDotTol));
		}
		Test.TestTrue(FString::Printf(TEXT("%s: Adapter = direkter BFRS-Lauf"), *TestName), bOk);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsRocketSimFlightReference, TEXT("Blechfussball.RocketSim.FlightReference"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsRocketSimFlightReference::RunTest(const FString& Parameters)
{
	// Freier Flug ohne Autokontakt: Ball BF (0,0,500), Vel (400,150,500),
	// Auto fern bei (-4000,0) mit neutraler Eingabe. 360 RS-Ticks (3 s),
	// Vergleich an jedem zweiten RS-Tick (Adapter Step(1/60)).
	const FVector BallStartPos(0.f, 0.f, 500.f);
	const FVector BallStartVel(400.f, 150.f, 500.f);
	const FVector CarStartPos(-4000.f, 0.f, BFConfig::CarRestOffset);
	constexpr int32 NumSamples = 180; // je 2 RS-Ticks

	int32 Arena = -1;
	int32 DirectCar = -1;
	FString Err;
	if (!TestTrue(TEXT("Direkte Arena"), EnsureDirectArena(Arena, DirectCar, Err)))
	{
		AddInfo(TEXT("Direkte Arena-Fehler: ") + Err);
		return false;
	}
	FBFPhysicsRocketSim Phys;
	if (!TestTrue(TEXT("Adapter"), EnsureAdapter(Phys, Err)))
	{
		AddInfo(TEXT("Adapter-Fehler: ") + Err);
		BFRS::DestroyArena(Arena);
		return false;
	}

	// Identische Startzustände (jeweils in der eigenen Koordinatenwelt gesetzt).
	BFRS::SetCarState(Arena, DirectCar, BFToRSVec(CarStartPos), BFToRSQuat(FQuat::Identity),
		FVector::ZeroVector, FVector::ZeroVector, 33.f);
	BFRS::SetBallState(Arena, BFToRSVec(BallStartPos), BFToRSQuat(FQuat::Identity), BFToRSVec(BallStartVel), FVector::ZeroVector);
	FBFPhysCarState CarIn;
	CarIn.Slot = 0; CarIn.Team = 0; CarIn.Pos = CarStartPos; CarIn.Rot = FQuat::Identity;
	CarIn.Vel = FVector::ZeroVector; CarIn.AngVel = FVector::ZeroVector; CarIn.Boost = 33.f;
	TestTrue(TEXT("Adapter Auto gesetzt"), Phys.SetCarState(0, CarIn));
	FBFPhysBallState BallIn;
	BallIn.Pos = BallStartPos; BallIn.Rot = FQuat::Identity; BallIn.Vel = BallStartVel; BallIn.AngVel = FVector::ZeroVector;
	TestTrue(TEXT("Adapter Ball gesetzt"), Phys.SetBallState(BallIn));
	const FBFInput Neutral;
	SetDirectInput(Arena, DirectCar, Neutral);
	Phys.SetCarInput(0, Neutral);

	// Kennzahlen je Lauf aus den gemeinsamen (zweizyklischen) Stichproben.
	struct FFlightMetrics
	{
		float ApexZ = 0.f;
		int32 ApexSample = -1;      // Stichproben-Index (je 2 RS-Ticks)
		int32 SignChangeSample = -1; // erster Stichproben-Index mit Vel.Z <= 0 nach Vel.Z > 0
		int32 LandingSample = -1;    // erste Stichprobe nahe Boden (Pos.Z <= BallRadius+5, Vel.Z < 0)
		FVector LandingPos = FVector::ZeroVector;
		bool bPrevVelZPositive = true;
	};
	FFlightMetrics DirectM, AdapterM;
	bool bOk = true;
	FFirstDivergence First;

	for (int32 Sample = 1; Sample <= NumSamples; ++Sample)
	{
		BFRS::Step(Arena, 1);
		BFRS::Step(Arena, 1);
		Phys.Step(1.f / 60.f);

		BFRS::FBFRSMappedCar DirectCarState;
		BFRS::FBFRSBall DirectBallState;
		FBFPhysCarState AdapterCarState;
		FBFPhysBallState AdapterBallState;
		if (!TestTrue(TEXT("Direkte Zustände lesbar"), BFRS::GetCarState(Arena, DirectCar, DirectCarState) && BFRS::GetBallState(Arena, DirectBallState)))
		{
			BFRS::DestroyArena(Arena);
			return false;
		}
		if (!TestTrue(TEXT("Adapter-Zustände lesbar"), Phys.GetCarState(0, AdapterCarState) && Phys.GetBallState(AdapterBallState)))
		{
			BFRS::DestroyArena(Arena);
			return false;
		}
		const int32 RsTick = Sample * 2;
		const FBFState DC = DirectCarToBF(DirectCarState);
		const FBFState AB = AdapterBallToBF(AdapterBallState);
		CompareStates(TEXT("Car"), DC, AdapterCarToBF(AdapterCarState), RsTick, First, bOk);
		CompareStates(TEXT("Ball"), DirectBallToBF(DirectBallState), AB, RsTick, First, bOk);

		// Kennzahlen aus denselben Stichproben beider Läufe.
		for (FFlightMetrics* M : { &DirectM, &AdapterM })
		{
			const FBFState& Ball = (M == &DirectM) ? DirectBallToBF(DirectBallState) : AB;
			if (Ball.Pos.Z > M->ApexZ)
			{
				M->ApexZ = Ball.Pos.Z;
				M->ApexSample = Sample;
			}
			if (M->SignChangeSample < 0 && M->bPrevVelZPositive && Ball.Vel.Z <= 0.f)
				M->SignChangeSample = Sample;
			if (Ball.Vel.Z > 0.f) M->bPrevVelZPositive = true;
			if (M->LandingSample < 0 && Ball.Pos.Z <= BFConfig::BallRadius + 5.f && Ball.Vel.Z < 0.f)
			{
				M->LandingSample = Sample;
				M->LandingPos = Ball.Pos;
			}
		}
	}

	AddInfo(FString::Printf(TEXT("FlightReference direkt: ApexZ=%.3f (Stichprobe %d), Vorzeichenwechsel Vel.Z Stichprobe %d, Landung Stichprobe %d Pos=(%.2f, %.2f, %.2f)"),
		DirectM.ApexZ, DirectM.ApexSample, DirectM.SignChangeSample, DirectM.LandingSample,
		DirectM.LandingPos.X, DirectM.LandingPos.Y, DirectM.LandingPos.Z));
	AddInfo(FString::Printf(TEXT("FlightReference Adapter: ApexZ=%.3f (Stichprobe %d), Vorzeichenwechsel Vel.Z Stichprobe %d, Landung Stichprobe %d Pos=(%.2f, %.2f, %.2f)"),
		AdapterM.ApexZ, AdapterM.ApexSample, AdapterM.SignChangeSample, AdapterM.LandingSample,
		AdapterM.LandingPos.X, AdapterM.LandingPos.Y, AdapterM.LandingPos.Z));
	TestTrue(TEXT("Freiflug: Vorzeichenwechsel Vel.Z in beiden Läufen gefunden"), DirectM.SignChangeSample >= 0 && AdapterM.SignChangeSample >= 0);
	TestTrue(TEXT("Freiflug: Bodenkontakt in beiden Läufen gefunden"), DirectM.LandingSample >= 0 && AdapterM.LandingSample >= 0);
	TestTrue(TEXT("Freiflug: Apex-Höhe übereinstimmend"), FMath::Abs(DirectM.ApexZ - AdapterM.ApexZ) <= 0.01f);
	TestTrue(TEXT("Freiflug: Vorzeichenwechsel zur selben Stichprobe"), DirectM.SignChangeSample == AdapterM.SignChangeSample);
	TestTrue(TEXT("Freiflug: Landung zur selben Stichprobe"), DirectM.LandingSample == AdapterM.LandingSample);
	TestTrue(TEXT("Freiflug: Landepunkt übereinstimmend"), (DirectM.LandingPos - AdapterM.LandingPos).Size() <= 0.01f);
	ReportDivergence(*this, TEXT("FlightReference"), First, bOk);
	BFRS::DestroyArena(Arena);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsRocketSimCarBallReference, TEXT("Blechfussball.RocketSim.CarBallReference"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsRocketSimCarBallReference::RunTest(const FString& Parameters)
{
	// Zwei reproduzierbare Kontakte mit Ballmasse 30:
	//  (a) zentraler harter Kontakt: Auto (-300,0) Gas+Boost auf ruhenden Ball (0,0,93.25)
	//  (b) außermittiger Kontakt: Auto (-300,80) nur Gas auf ruhenden Ball (0,0,93.25)
	// Je Kontakt: direkter und Adapter-Lauf synchron, tickweise (2 RS-Ticks)
	// Auto- und Ballzustand vergleichen; physikalischer Kontakt (BallHitTick-
	// Wechsel im direkten Lauf) getrennt vom BallHit-Ereignis (ConsumeEvents)
	// protokollieren.
	struct FScenario
	{
		FString Name;
		FVector CarStart;
		FBFInput Input;
		int32 NumSamples; // je 2 RS-Ticks
	};
	const FScenario Scenarios[] =
	{
		{ TEXT("Zentral"), FVector(-300.f, 0.f, BFConfig::CarRestOffset), FBFInput(1.f, 0.f, false, true, false), 90 },   // 1,5 s, Throttle+Boost
		{ TEXT("Aussermittig"), FVector(-300.f, 80.f, BFConfig::CarRestOffset), FBFInput(1.f, 0.f, false, false, false), 120 }, // 2 s, nur Throttle
	};
	const FVector BallStart(0.f, 0.f, 93.25f);
	bool bAllOk = true;

	for (const FScenario& Scenario : Scenarios)
	{
		int32 Arena = -1;
		int32 DirectCar = -1;
		FString Err;
		if (!TestTrue(FString::Printf(TEXT("%s: direkte Arena"), *Scenario.Name), EnsureDirectArena(Arena, DirectCar, Err)))
		{
			AddInfo(FString::Printf(TEXT("%s: direkte Arena-Fehler: %s"), *Scenario.Name, *Err));
			bAllOk = false;
			continue;
		}
		FBFPhysicsRocketSim Phys;
		if (!TestTrue(FString::Printf(TEXT("%s: Adapter"), *Scenario.Name), EnsureAdapter(Phys, Err)))
		{
			AddInfo(FString::Printf(TEXT("%s: Adapter-Fehler: %s"), *Scenario.Name, *Err));
			BFRS::DestroyArena(Arena);
			bAllOk = false;
			continue;
		}

		BFRS::SetCarState(Arena, DirectCar, BFToRSVec(Scenario.CarStart), BFToRSQuat(FQuat::Identity),
			FVector::ZeroVector, FVector::ZeroVector, 100.f);
		BFRS::SetBallState(Arena, BFToRSVec(BallStart), BFToRSQuat(FQuat::Identity), FVector::ZeroVector, FVector::ZeroVector);
		FBFPhysCarState CarIn;
		CarIn.Slot = 0; CarIn.Team = 0; CarIn.Pos = Scenario.CarStart; CarIn.Rot = FQuat::Identity;
		CarIn.Vel = FVector::ZeroVector; CarIn.AngVel = FVector::ZeroVector; CarIn.Boost = 100.f;
		TestTrue(FString::Printf(TEXT("%s: Adapter Auto gesetzt"), *Scenario.Name), Phys.SetCarState(0, CarIn));
		FBFPhysBallState BallIn;
		BallIn.Pos = BallStart; BallIn.Rot = FQuat::Identity; BallIn.Vel = FVector::ZeroVector; BallIn.AngVel = FVector::ZeroVector;
		TestTrue(FString::Printf(TEXT("%s: Adapter Ball gesetzt"), *Scenario.Name), Phys.SetBallState(BallIn));
		SetDirectInput(Arena, DirectCar, Scenario.Input);
		Phys.SetCarInput(0, Scenario.Input);

		// Vorzustand (Stichprobe vor dem Kontakt) je Lauf.
		FBFState DirectCarPre, DirectBallPre, AdapterCarPre, AdapterBallPre;
		FBFState DirectCarPost, DirectBallPost, AdapterCarPost, AdapterBallPost;
		bool bHavePre = false;
		bool bContactFound = false;
		uint64_t PrevHitTick = 0;
		uint64_t ContactHitTick = 0;
		FVector ContactHitPosBF = FVector::ZeroVector;
		FVector ContactHitRelBF = FVector::ZeroVector;
		FVector ContactHitExtraBF = FVector::ZeroVector;
		int32 ContactSample = -1;

		// Adapter-BallHit-Ereignisse getrennt sammeln.
		int32 BallHitEventCount = 0;
		float BallHitEventPeak = 0.f;
		int32 BallHitEventSlot = -1;
		FVector BallHitEventPos = FVector::ZeroVector;

		bool bOk = true;
		FFirstDivergence First;
		FBFState PrevDirectCar, PrevDirectBall, PrevAdapterCar, PrevAdapterBall;
		for (int32 Sample = 1; Sample <= Scenario.NumSamples; ++Sample)
		{
			BFRS::Step(Arena, 1);
			BFRS::Step(Arena, 1);
			Phys.Step(1.f / 60.f);
			for (const FBFPhysEvent& Ev : Phys.ConsumeEvents())
			{
				if (Ev.Type == EBFPhysEventType::BallHit)
				{
					++BallHitEventCount;
					if (Ev.Strength > BallHitEventPeak)
					{
						BallHitEventPeak = Ev.Strength;
						BallHitEventSlot = Ev.Slot;
						BallHitEventPos = Ev.Pos;
					}
				}
			}

			BFRS::FBFRSMappedCar DirectCarState;
			BFRS::FBFRSBall DirectBallState;
			FBFPhysCarState AdapterCarState;
			FBFPhysBallState AdapterBallState;
			if (!TestTrue(FString::Printf(TEXT("%s: direkte Zustände lesbar"), *Scenario.Name),
				BFRS::GetCarState(Arena, DirectCar, DirectCarState) && BFRS::GetBallState(Arena, DirectBallState)))
			{
				BFRS::DestroyArena(Arena);
				bAllOk = false;
				break;
			}
			if (!TestTrue(FString::Printf(TEXT("%s: Adapter-Zustände lesbar"), *Scenario.Name),
				Phys.GetCarState(0, AdapterCarState) && Phys.GetBallState(AdapterBallState)))
			{
				BFRS::DestroyArena(Arena);
				bAllOk = false;
				break;
			}
			const int32 RsTick = Sample * 2;
			const FBFState DC = DirectCarToBF(DirectCarState);
			const FBFState DB = DirectBallToBF(DirectBallState);
			const FBFState AC = AdapterCarToBF(AdapterCarState);
			const FBFState AB = AdapterBallToBF(AdapterBallState);
			CompareStates(TEXT("Car"), DC, AC, RsTick, First, bOk);
			CompareStates(TEXT("Ball"), DB, AB, RsTick, First, bOk);

			// Physikalischer Kontakt: erster BallHitTick-Wechsel im direkten Lauf.
			if (!bContactFound && DirectCarState.BallHitValid && DirectCarState.BallHitTick != 0 &&
				DirectCarState.BallHitTick != ~0ULL && DirectCarState.BallHitTick != PrevHitTick)
			{
				bContactFound = true;
				ContactSample = Sample;
				ContactHitTick = DirectCarState.BallHitTick;
				ContactHitPosBF = RSToBFVec(DirectCarState.BallHitPos);
				ContactHitRelBF = RSToBFVec(DirectCarState.BallHitRelativePos);
				ContactHitExtraBF = RSToBFVec(DirectCarState.BallHitExtraVel);
				DirectCarPost = DC;
				DirectBallPost = DB;
				AdapterCarPost = AC;
				AdapterBallPost = AB;
				if (bHavePre)
				{
					DirectCarPre = PrevDirectCar;
					DirectBallPre = PrevDirectBall;
					AdapterCarPre = PrevAdapterCar;
					AdapterBallPre = PrevAdapterBall;
				}
			}
			PrevHitTick = DirectCarState.BallHitTick;
			PrevDirectCar = DC;
			PrevDirectBall = DB;
			PrevAdapterCar = AC;
			PrevAdapterBall = AB;
			bHavePre = true;
		}

		AddInfo(FString::Printf(TEXT("%s: physikalischer Kontakt (direkt, BallHitTick-Wechsel) gefunden=%s Stichprobe=%d HitTick=%llu BallHitPos(BF)=(%.2f, %.2f, %.2f) RelPos=(%.2f, %.2f, %.2f) ExtraVel=(%.2f, %.2f, %.2f)"),
			*Scenario.Name, bContactFound ? TEXT("ja") : TEXT("nein"), ContactSample,
			(unsigned long long)ContactHitTick,
			ContactHitPosBF.X, ContactHitPosBF.Y, ContactHitPosBF.Z,
			ContactHitRelBF.X, ContactHitRelBF.Y, ContactHitRelBF.Z,
			ContactHitExtraBF.X, ContactHitExtraBF.Y, ContactHitExtraBF.Z));
		AddInfo(FString::Printf(TEXT("%s: BallHit-Ereignis (Adapter ConsumeEvents, Schwelle 100 uu/s, Vier-Schritt-Fenster) Anzahl=%d PeakStrength=%.2f Slot=%d Pos=(%.2f, %.2f, %.2f)"),
			*Scenario.Name, BallHitEventCount, BallHitEventPeak, BallHitEventSlot,
			BallHitEventPos.X, BallHitEventPos.Y, BallHitEventPos.Z));
		if (bContactFound && bHavePre)
		{
			AddInfo(FString::Printf(TEXT("%s: vor Kontakt direkt AutoVel=(%.2f, %.2f, %.2f) BallVel=(%.2f, %.2f, %.2f) | nach Kontakt AutoVel=(%.2f, %.2f, %.2f) BallVel=(%.2f, %.2f, %.2f) BallAngVel=(%.3f, %.3f, %.3f)"),
				*Scenario.Name,
				DirectCarPre.Vel.X, DirectCarPre.Vel.Y, DirectCarPre.Vel.Z,
				DirectBallPre.Vel.X, DirectBallPre.Vel.Y, DirectBallPre.Vel.Z,
				DirectCarPost.Vel.X, DirectCarPost.Vel.Y, DirectCarPost.Vel.Z,
				DirectBallPost.Vel.X, DirectBallPost.Vel.Y, DirectBallPost.Vel.Z,
				DirectBallPost.AngVel.X, DirectBallPost.AngVel.Y, DirectBallPost.AngVel.Z));
			// Kontakt-Zustände explizit vergleichen (bereits tickweise geprüft,
			// hier als Kontaktmetrik ausgewiesen).
			bool bContactOk = true;
			FFirstDivergence ContactFirst;
			CheckVec(TEXT("Kontakt.AutoVel"), DirectCarPost.Vel, AdapterCarPost.Vel, VelTol, ContactSample * 2, ContactFirst, bContactOk);
			CheckVec(TEXT("Kontakt.BallVel"), DirectBallPost.Vel, AdapterBallPost.Vel, VelTol, ContactSample * 2, ContactFirst, bContactOk);
			CheckVec(TEXT("Kontakt.BallAngVel"), DirectBallPost.AngVel, AdapterBallPost.AngVel, AngVelTol, ContactSample * 2, ContactFirst, bContactOk);
			CheckVec(TEXT("Kontakt.BallPos"), DirectBallPost.Pos, AdapterBallPost.Pos, PosTol, ContactSample * 2, ContactFirst, bContactOk);
			TestTrue(FString::Printf(TEXT("%s: Kontakt-Zustand (Auto-/Ballgeschwindigkeit, Ball-AngVel, Ballposition) übereinstimmend"), *Scenario.Name), bContactOk);
		}
		TestTrue(FString::Printf(TEXT("%s: physikalischer Kontakt gefunden"), *Scenario.Name), bContactFound);
		ReportDivergence(*this, FString::Printf(TEXT("%s"), *Scenario.Name), First, bOk);
		bAllOk = bAllOk && bOk && bContactFound;
		BFRS::DestroyArena(Arena);
	}
	return bAllOk;
}

// P10i - Wand-, Rampen- und Tor-Messmatrix (Messung, keine Physikaenderung).
// Derselbe Ballzustand laeuft direkt ueber BFRS und ueber den Adapter
// FBFPhysicsRocketSim (zwei RS-Ticks je 1/60-s-Schritt wie P10f). Geprueft:
// Adapter = direkter BFRS-Lauf zu jedem Vergleichszeitpunkt; kein
// Tunneling/offener Uebergang (Durchdringung gegen die analytische Flaeche
// hoechstens 30 uu, Toleranz wie RocketSim.MeshCollision); tatsaechlicher
// Aufprall (Abweichung vom freien Fall); Tor nur im Torraum und je
// Ueberquerung einmal. RocketSim meldet waehrend des Torraums je Tick (Pegel
// IsBallScored: |BF.X| > goalBaseThresholdY + Ballradius = 5215,5), der
// Adapter sperrt (bGoalLocked) und meldet je Ueberquerung genau einmal.
// Koordinaten: BF (X Laenge, Tore bei +-FieldHalfLength, Y Breite, Z Hoch).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsRocketSimArenaContacts, TEXT("Blechfussball.RocketSim.ArenaContacts"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsRocketSimArenaContacts::RunTest(const FString& Parameters)
{
	const float R = BFConfig::BallRadius;
	const float H = BFConfig::FieldHeight;
	const float HalfL = BFConfig::FieldHalfLength;
	const float HalfW = BFConfig::FieldHalfWidth;
	const float GoalW = BFConfig::GoalHalfWidth;
	const float GoalH = BFConfig::GoalHeight;
	const float GoalD = BFConfig::GoalDepth;
	const float Rf = BFArenaGeometry::FloorWallRampRadius;
	const float Rc = BFArenaGeometry::WallCeilingRampRadius;
	const float Tol = 2.f; // technische Toleranz der Durchdringungsprobe (uu)

	// Wandprofil einer geraden Wand (Innenabstand d, Hoehe z) wie
	// BFArenaGeometry: gerade Wand mit Boden-Fase Rf und Decken-Fase Rc.
	// Rueckgabe > 0: Ballmittelpunkt naeher an Wand/Boden/Decke als R.
	auto WallProfilePen = [R, H, Rf, Rc](float d, float z) -> float
	{
		float Pen = 0.f;
		if (d >= Rf) Pen = FMath::Max(Pen, R - z);
		if (d >= Rc) Pen = FMath::Max(Pen, z - (H - R));
		if (z >= Rf && z <= H - Rc) Pen = FMath::Max(Pen, R - d);
		if (d < Rf && z < Rf)
			Pen = FMath::Max(Pen, (float)FVector2D::Distance(FVector2D(d, z), FVector2D(Rf, Rf)) - (Rf - R));
		if (d < Rc && z > H - Rc)
			Pen = FMath::Max(Pen, (float)FVector2D::Distance(FVector2D(d, z), FVector2D(Rc, H - Rc)) - (Rc - R));
		return Pen;
	};
	// Seiten-/Stirnwand in der Kantenmitte (fern von Ecken und Tor).
	auto PenSide = [HalfW, &WallProfilePen](const FVector& P, float Side) -> float
	{
		return WallProfilePen(HalfW - Side * (float)P.Y, (float)P.Z);
	};
	auto PenEnd = [HalfL, &WallProfilePen](const FVector& P, float Side) -> float
	{
		return WallProfilePen(HalfL - Side * (float)P.X, (float)P.Z);
	};

	// Grundriss-Umriss (BFArenaGeometry::BuildWallOutline inkl. 45-Grad-Ecken
	// und Uebergangsboegen): Abstand im Feld positiv, aussen negativ. Gilt
	// fuer Waende zwischen Boden- und Decken-Fase.
	const TArray<BFArenaGeometry::FBFWallOutlineEdge> Outline = BFArenaGeometry::BuildWallOutline();
	auto OutlineSignedDist = [&Outline](const FVector& P) -> float
	{
		const FVector2D Q(P.X, P.Y);
		float MinDist = FLT_MAX;
		float MaxOut = 0.f;
		bool bOutside = false;
		for (const BFArenaGeometry::FBFWallOutlineEdge& E : Outline)
		{
			const FVector2D D = E.B - E.A;
			const float Len2 = (float)D.SizeSquared();
			const float T = Len2 > 0.f ? FMath::Clamp((float)FVector2D::DotProduct(Q - E.A, D) / Len2, 0.f, 1.f) : 0.f;
			const FVector2D C = E.A + D * T;
			const float Dist = (float)FVector2D::Distance(Q, C);
			MinDist = FMath::Min(MinDist, Dist);
			if ((float)FVector2D::DotProduct(Q - E.A, E.Out) > 0.f)
			{
				bOutside = true;
				MaxOut = FMath::Max(MaxOut, Dist);
			}
		}
		return bOutside ? -MaxOut : MinDist;
	};
	auto PenOutline = [R, Rf, H, Rc, &OutlineSignedDist](const FVector& P) -> float
	{
		float Pen = R - (float)P.Z; // Boden
		if (P.Z >= Rf && P.Z <= H - Rc) Pen = FMath::Max(Pen, R - OutlineSignedDist(P));
		return Pen;
	};

	// Feldwaende plus Torraum: Tormund GoalHalfWidth x GoalHeight, im Torraum
	// Rueckwand-Cap bei FieldHalfLength + GoalDepth (BFArenaGeometry::BuildGoals).
	auto PenGoalArea = [R, H, HalfL, HalfW, GoalW, GoalH, GoalD, Tol](const FVector& P) -> float
	{
		float Pen = R - (float)P.Z;
		Pen = FMath::Max(Pen, FMath::Abs((float)P.Y) - (HalfW - R + Tol));
		Pen = FMath::Max(Pen, (float)P.Z - (H - R + Tol));
		const float Ax = FMath::Abs((float)P.X);
		const float Ay = FMath::Abs((float)P.Y);
		if (Ax <= HalfL - R + Tol) return Pen;
		const bool bMouth = Ay <= GoalW - R + Tol && P.Z <= GoalH - R + Tol;
		if (bMouth) return FMath::Max(Pen, Ax - (HalfL + GoalD - R + Tol));
		return FMath::Max(Pen, Ax - (HalfL - R + Tol));
	};

	struct FContactStats
	{
		bool bStatesOk = true;
		FFirstDivergence First;
		int32 DirectGoals = 0;
		int32 AdapterGoals = 0;
		int32 DirectFirstGoalSample = -1;
		int32 AdapterFirstGoalSample = -1;
		int32 DirectGoalTeam = -1;
		int32 AdapterGoalTeam = -1;
		FVector DirectGoalPos = FVector::ZeroVector;
		FVector AdapterGoalPos = FVector::ZeroVector;
		float MaxPen = 0.f;
		FVector MaxPenPos = FVector::ZeroVector;
		float MaxSpeed = 0.f;
		FVector FinalPos = FVector::ZeroVector;
		FVector FinalVel = FVector::ZeroVector;
	};

	FContactStats St;
	auto RunContact = [&](const FString& Name, const FVector& StartPos, const FVector& StartVel, int32 NumSamples,
		TFunctionRef<float(const FVector&)> PenFn, int32 GoalTeam)
	{
		St = FContactStats();
		int32 Arena = -1;
		int32 DirectCar = -1;
		FString Err;
		if (!TestTrue(Name + TEXT(": direkte Arena"), EnsureDirectArena(Arena, DirectCar, Err)))
		{
			AddInfo(Name + TEXT(": direkte Arena-Fehler: ") + Err);
			ReportDivergence(*this, Name, St.First, false);
			return;
		}
		FBFPhysicsRocketSim Phys;
		if (!TestTrue(Name + TEXT(": Adapter"), EnsureAdapter(Phys, Err)))
		{
			AddInfo(Name + TEXT(": Adapter-Fehler: ") + Err);
			BFRS::DestroyArena(Arena);
			ReportDivergence(*this, Name, St.First, false);
			return;
		}
		// Auto weit weg parken (beide Laeufe identisch): nur die Flaeche wirkt.
		const FVector CarPark(-4000.f, 0.f, BFConfig::CarRestOffset);
		BFRS::SetCarState(Arena, DirectCar, BFToRSVec(CarPark), BFToRSQuat(FQuat::Identity),
			FVector::ZeroVector, FVector::ZeroVector, 0.f);
		FBFPhysCarState CarIn;
		CarIn.Slot = 0; CarIn.Team = 0; CarIn.Pos = CarPark; CarIn.Rot = FQuat::Identity;
		CarIn.Vel = FVector::ZeroVector; CarIn.AngVel = FVector::ZeroVector; CarIn.Boost = 0.f;
		TestTrue(Name + TEXT(": Adapter-Auto geparkt"), Phys.SetCarState(0, CarIn));
		// Ball in beiden Laeufen identisch setzen.
		BFRS::SetBallState(Arena, BFToRSVec(StartPos), BFToRSQuat(FQuat::Identity), BFToRSVec(StartVel), FVector::ZeroVector);
		FBFPhysBallState BallIn;
		BallIn.Pos = StartPos; BallIn.Rot = FQuat::Identity; BallIn.Vel = StartVel; BallIn.AngVel = FVector::ZeroVector;
		TestTrue(Name + TEXT(": Adapter-Ball gesetzt"), Phys.SetBallState(BallIn));
		const FBFInput Neutral;
		SetDirectInput(Arena, DirectCar, Neutral);
		Phys.SetCarInput(0, Neutral);
		TArray<BFRS::FBFRSArenaEvent> Discard;
		BFRS::ConsumeEvents(Arena, Discard);
		Phys.ConsumeEvents();

		for (int32 Sample = 1; Sample <= NumSamples; ++Sample)
		{
			BFRS::Step(Arena, 1);
			BFRS::Step(Arena, 1);
			Phys.Step(1.f / 60.f);
			BFRS::FBFRSBall DirectBallState;
			BFRS::GetBallState(Arena, DirectBallState);
			const FBFState DB = DirectBallToBF(DirectBallState);
			TArray<BFRS::FBFRSArenaEvent> DirectEvents;
			BFRS::ConsumeEvents(Arena, DirectEvents);
			for (const BFRS::FBFRSArenaEvent& Ev : DirectEvents)
			{
				if (Ev.Type != BFRS::EBFRSArenaEventType::Goal) continue;
				if (St.DirectFirstGoalSample < 0)
				{
					St.DirectFirstGoalSample = Sample;
					St.DirectGoalPos = DB.Pos;
					St.DirectGoalTeam = Ev.Team;
				}
				++St.DirectGoals;
			}
			for (const FBFPhysEvent& Ev : Phys.ConsumeEvents())
			{
				if (Ev.Type != EBFPhysEventType::Goal) continue;
				if (St.AdapterFirstGoalSample < 0)
				{
					St.AdapterFirstGoalSample = Sample;
					St.AdapterGoalPos = Ev.Pos;
					St.AdapterGoalTeam = Ev.Team;
				}
				++St.AdapterGoals;
			}
			BFRS::FBFRSMappedCar DirectCarState;
			FBFPhysCarState AdapterCarState;
			FBFPhysBallState AdapterBallState;
			if (!BFRS::GetCarState(Arena, DirectCar, DirectCarState) || !Phys.GetCarState(0, AdapterCarState) || !Phys.GetBallState(AdapterBallState))
			{
				St.bStatesOk = false;
				break;
			}
			const int32 RsTick = Sample * 2;
			CompareStates(TEXT("Car"), DirectCarToBF(DirectCarState), AdapterCarToBF(AdapterCarState), RsTick, St.First, St.bStatesOk);
			CompareStates(TEXT("Ball"), DB, AdapterBallToBF(AdapterBallState), RsTick, St.First, St.bStatesOk);
			const float Pen = PenFn(DB.Pos);
			if (Pen > St.MaxPen)
			{
				St.MaxPen = Pen;
				St.MaxPenPos = DB.Pos;
			}
			St.MaxSpeed = FMath::Max(St.MaxSpeed, (float)DB.Vel.Size());
			St.FinalPos = DB.Pos;
			St.FinalVel = DB.Vel;
		}

		const float Seconds = (float)NumSamples / 60.f;
		const FVector FreeVel = StartVel + FVector(0.f, 0.f, -BFConfig::BallGravity * Seconds);
		const float Deviation = (float)(St.FinalVel - FreeVel).Size();
		AddInfo(FString::Printf(TEXT("%s: Durchdringung max %.2f uu bei (%.1f, %.1f, %.1f); Abweichung freier Fall %.0f uu/s; Tempo max %.0f; Ende (%.1f, %.1f, %.1f) Vel (%.0f, %.0f, %.0f); Tor direkt=%d (Sample %d) Adapter=%d (Sample %d)"),
			*Name, St.MaxPen, St.MaxPenPos.X, St.MaxPenPos.Y, St.MaxPenPos.Z, Deviation, St.MaxSpeed,
			St.FinalPos.X, St.FinalPos.Y, St.FinalPos.Z, St.FinalVel.X, St.FinalVel.Y, St.FinalVel.Z,
			St.DirectGoals, St.DirectFirstGoalSample, St.AdapterGoals, St.AdapterFirstGoalSample));
		TestTrue(FString::Printf(TEXT("%s: kein Tunneling (Durchdringung %.2f uu <= 30 uu)"), *Name, St.MaxPen), St.MaxPen <= 30.f);
		TestTrue(FString::Printf(TEXT("%s: Aufprall erkennbar (Abweichung vom freien Fall %.0f uu/s > 150)"), *Name, Deviation), Deviation > 150.f);
		if (GoalTeam >= 0)
		{
			const float Side = GoalTeam == 0 ? 1.f : -1.f;
			const float ScoreX = BFConfig::GoalBaseThresholdY + R; // 5215,5 = RocketSim IsBallScored
			const FVector GP = St.DirectGoalPos;
			AddInfo(FString::Printf(TEXT("%s: Tor bei (%.1f, %.1f, %.1f), Team direkt=%d Adapter=%d"),
				*Name, GP.X, GP.Y, GP.Z, St.DirectGoalTeam, St.AdapterGoalTeam));
			TestTrue(FString::Printf(TEXT("%s: Tor direkt erkannt (Anzahl %d)"), *Name, St.DirectGoals), St.DirectGoals >= 1);
			TestTrue(FString::Printf(TEXT("%s: Adapter meldet genau ein Tor (Anzahl %d)"), *Name, St.AdapterGoals), St.AdapterGoals == 1);
			TestTrue(FString::Printf(TEXT("%s: Tor im selben Sample (direkt %d, Adapter %d)"), *Name, St.DirectFirstGoalSample, St.AdapterFirstGoalSample),
				St.DirectFirstGoalSample >= 0 && St.DirectFirstGoalSample == St.AdapterFirstGoalSample);
			TestTrue(FString::Printf(TEXT("%s: Tor-Team direkt %d / Adapter %d"), *Name, St.DirectGoalTeam, St.AdapterGoalTeam),
				St.DirectGoalTeam == GoalTeam && St.AdapterGoalTeam == GoalTeam);
			TestTrue(FString::Printf(TEXT("%s: Tor nur im Torraum (%.1f, %.1f, %.1f)"), *Name, GP.X, GP.Y, GP.Z),
				GP.X * Side >= ScoreX - 3.f && GP.X * Side <= HalfL + GoalD && FMath::Abs(GP.Y) <= GoalW && GP.Z <= GoalH && GP.Z >= 0.f);
			TestTrue(FString::Printf(TEXT("%s: Adapter-Torposition wie direkt"), *Name), (St.AdapterGoalPos - GP).Size() <= 1.f);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s: kein Tor direkt (Anzahl %d)"), *Name, St.DirectGoals), St.DirectGoals == 0);
			TestTrue(FString::Printf(TEXT("%s: kein Tor im Adapter (Anzahl %d)"), *Name, St.AdapterGoals), St.AdapterGoals == 0);
		}
		ReportDivergence(*this, Name, St.First, St.bStatesOk);
		BFRS::DestroyArena(Arena);
	};

	// --- Ebene Flaechen ---
	RunContact(TEXT("Seitenwand +Y 3000"), FVector(0.f, 2500.f, 500.f), FVector(0.f, 3000.f, 0.f), 60,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);
	RunContact(TEXT("Seitenwand -Y schraeg 3000"), FVector(0.f, -2500.f, 700.f), FVector(0.f, -3000.f, 600.f), 60,
		[&](const FVector& P) { return PenSide(P, -1.f); }, -1);
	RunContact(TEXT("Stirnwand +X ausserhalb Tor 3000"), FVector(3400.f, 2500.f, 500.f), FVector(3000.f, 0.f, 0.f), 60,
		[&](const FVector& P) { return PenEnd(P, 1.f); }, -1);
	RunContact(TEXT("Stirnwand -X ausserhalb Tor 3000"), FVector(-3400.f, -2500.f, 500.f), FVector(-3000.f, 0.f, 0.f), 60,
		[&](const FVector& P) { return PenEnd(P, -1.f); }, -1);
	RunContact(TEXT("Boden 1000"), FVector(0.f, 0.f, 800.f), FVector(0.f, 0.f, -1000.f), 60,
		[&](const FVector& P) { return R - (float)P.Z; }, -1);
	RunContact(TEXT("Decke 2500"), FVector(0.f, 0.f, 1200.f), FVector(0.f, 0.f, 2500.f), 60,
		[&](const FVector& P) { return (float)P.Z - (H - R); }, -1);

	// --- Ecken (45-Grad-Ebene und Uebergangsbogen) ---
	RunContact(TEXT("Ecke +X+Y 45 Grad 3000"), FVector(3300.f, 3300.f, 400.f), FVector(2121.32f, 2121.32f, 0.f), 60,
		[&](const FVector& P) { return PenOutline(P); }, -1);
	RunContact(TEXT("Ecke -X-Y Bogen 6000"), FVector(-3500.f, -3500.f, 400.f), FVector(-4242.64f, -4242.64f, 0.f), 30,
		[&](const FVector& P) { return PenOutline(P); }, -1);
	RunContact(TEXT("Ecke laengs an der Seitenwand 3000"), FVector(3450.f, 4000.f, 600.f), FVector(3000.f, 0.f, 0.f), 24,
		[&](const FVector& P) { return PenOutline(P); }, -1);
	RunContact(TEXT("Ecke +X+Y 45 Grad schraeg 3000"), FVector(3200.f, 2700.f, 500.f), FVector(2561.0f, 1562.5f, 0.f), 60,
		[&](const FVector& P) { return PenOutline(P); }, -1);

	// --- Boden-Wand-Rampe (mehrere Hoehen) ---
	RunContact(TEXT("Boden-Wand-Rampe +Y flach 3000"), FVector(0.f, 3200.f, 93.15f), FVector(0.f, 3000.f, 0.f), 60,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);
	RunContact(TEXT("Boden-Wand-Rampe +Y Hoehe 200 3000"), FVector(0.f, 3000.f, 200.f), FVector(0.f, 3000.f, 0.f), 60,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);
	RunContact(TEXT("Boden-Wand-Rampe Stirnwand +X Hoehe 120 3000"), FVector(3800.f, 2200.f, 120.f), FVector(3000.f, 0.f, 0.f), 60,
		[&](const FVector& P) { return PenEnd(P, 1.f); }, -1);

	// --- Wand-Decke-Rampe ---
	RunContact(TEXT("Wand-Decke-Rampe +Y 3000"), FVector(0.f, 3200.f, 1800.f), FVector(0.f, 3000.f, 0.f), 60,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);
	RunContact(TEXT("Wand-Decke-Rampe +Y schraeg 2691"), FVector(0.f, 3300.f, 1650.f), FVector(0.f, 2000.f, 1800.f), 45,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);
	RunContact(TEXT("Wand-Decke-Rampe +Y 6000"), FVector(0.f, 3000.f, 1900.f), FVector(0.f, 6000.f, 0.f), 24,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);

	// --- Pfosten, Querlatte (Tormund) ---
	RunContact(TEXT("Pfosten +Y 4000"), FVector(3600.f, 892.755f, 400.f), FVector(4000.f, 0.f, 0.f), 60,
		[&](const FVector& P) { return PenGoalArea(P); }, -1);
	RunContact(TEXT("Pfosten +Y 6000"), FVector(3300.f, 892.755f, 400.f), FVector(6000.f, 0.f, 0.f), 30,
		[&](const FVector& P) { return PenGoalArea(P); }, -1);
	RunContact(TEXT("Querlatte 4000"), FVector(4700.f, 0.f, 642.775f), FVector(4000.f, 0.f, 0.f), 60,
		[&](const FVector& P) { return PenGoalArea(P); }, -1);
	RunContact(TEXT("Querlatte 6000"), FVector(4300.f, 0.f, 642.775f), FVector(6000.f, 0.f, 0.f), 30,
		[&](const FVector& P) { return PenGoalArea(P); }, -1);

	// --- Tore: Torraum-Seitenwand, -Rueckwand, -Decke ---
	RunContact(TEXT("Torraum +X Seitenwand 2000/450"), FVector(4800.f, 600.f, 300.f), FVector(2000.f, 450.f, 0.f), 45,
		[&](const FVector& P) { return PenGoalArea(P); }, 0);
	RunContact(TEXT("Torraum +X Rueckwand 4000"), FVector(4200.f, 0.f, 300.f), FVector(4000.f, 0.f, 0.f), 60,
		[&](const FVector& P) { return PenGoalArea(P); }, 0);
	RunContact(TEXT("Torraum +X Decke 2500/1200"), FVector(5000.f, 0.f, 300.f), FVector(2500.f, 0.f, 1200.f), 30,
		[&](const FVector& P) { return PenGoalArea(P); }, 0);
	RunContact(TEXT("Torraum +X Rueckwand 6000"), FVector(4200.f, 0.f, 300.f), FVector(6000.f, 0.f, 0.f), 24,
		[&](const FVector& P) { return PenGoalArea(P); }, 0);

	// --- Spitzen (6000 uu/s) an Wand, Boden, Decke ---
	RunContact(TEXT("Seitenwand +Y 6000"), FVector(0.f, 3400.f, 500.f), FVector(0.f, 6000.f, 0.f), 20,
		[&](const FVector& P) { return PenSide(P, 1.f); }, -1);
	RunContact(TEXT("Stirnwand +X ueber dem Tor 6000"), FVector(3400.f, 1800.f, 750.f), FVector(6000.f, 0.f, 0.f), 24,
		[&](const FVector& P) { return PenGoalArea(P); }, -1);
	RunContact(TEXT("Boden 6000"), FVector(0.f, 0.f, 1500.f), FVector(0.f, 0.f, -6000.f), 18,
		[&](const FVector& P) { return R - (float)P.Z; }, -1);
	RunContact(TEXT("Decke 6000"), FVector(0.f, 0.f, 600.f), FVector(0.f, 0.f, 6000.f), 18,
		[&](const FVector& P) { return (float)P.Z - (H - R); }, -1);

	return true;
}
