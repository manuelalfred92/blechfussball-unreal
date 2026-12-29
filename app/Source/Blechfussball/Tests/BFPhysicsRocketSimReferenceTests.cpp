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
		else if (GoalTeam == -2) // Tor moeglich: nur Gleichheit beider Laeufe pruefen
		{
			TestTrue(FString::Printf(TEXT("%s: Tor direkt und Adapter gleich"), *Name), (St.DirectGoals > 0) == (St.AdapterGoals > 0));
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

	// --- Pfostenfuss: Rundung um den Pfosten (Ball und Auto) ---
	// Abstand zum echten Kollisionsnetz statt Formel: gilt auch auf der Rundung.
	TArray<FVector> PostTris;
	for (const BFArenaGeometry::FBFMesh& M : BFArenaGeometry::Build().AllMeshes())
	{
		for (int32 i = 0; i + 2 < M.Indices.Num(); i += 3)
		{
			const FVector& A = M.Vertices[M.Indices[i]];
			const FVector& B = M.Vertices[M.Indices[i + 1]];
			const FVector& C = M.Vertices[M.Indices[i + 2]];
			if (FMath::Max3(A.X, B.X, C.X) < 4000.f) continue;
			PostTris.Add(A); PostTris.Add(B); PostTris.Add(C);
		}
	}
	auto MeshDist = [&PostTris](const FVector& P) -> float
	{
		float Best = FLT_MAX;
		for (int32 i = 0; i + 2 < PostTris.Num(); i += 3)
			Best = FMath::Min(Best, (float)FVector::Dist(P, FMath::ClosestPointOnTriangleToPoint(P, PostTris[i], PostTris[i + 1], PostTris[i + 2])));
		return Best;
	};
	auto PenPost = [&](const FVector& P) { return FMath::Max(R - MeshDist(P), PenGoalArea(P)); };
	RunContact(TEXT("Pfostenfuss frontal flach 3000"), FVector(3800.f, 892.755f, 94.f), FVector(3000.f, 0.f, 0.f), 60, PenPost, -2);
	RunContact(TEXT("Pfostenfuss frontal flach 1000"), FVector(4400.f, 892.755f, 94.f), FVector(1000.f, 0.f, 0.f), 90, PenPost, -2);
	RunContact(TEXT("Pfostenfuss von aussen schraeg 2500"), FVector(4000.f, 1900.f, 94.f), FVector(1870.f, -1660.f, 0.f), 60, PenPost, -2);
	RunContact(TEXT("Pfostenfuss von innen schraeg 2500"), FVector(4000.f, 100.f, 94.f), FVector(2070.f, 1400.f, 0.f), 60, PenPost, -2);
	RunContact(TEXT("Pfostenfuss entlang der Stirnwand 2000"), FVector(4840.f, 2000.f, 100.f), FVector(0.f, -2000.f, 0.f), 60, PenPost, -2);

	auto RunCar = [&](const FString& Name, const FVector& StartPos, const FVector2D& Dir, float Speed)
	{
		int32 Arena = -1, Car = -1;
		FString Err;
		if (!TestTrue(Name + TEXT(": Arena"), EnsureDirectArena(Arena, Car, Err))) return;
		const FQuat Rot(FVector::UpVector, FMath::Atan2(Dir.Y, Dir.X));
		BFRS::SetCarState(Arena, Car, BFToRSVec(StartPos), BFToRSQuat(Rot), BFToRSVec(Rot.GetForwardVector() * Speed), FVector::ZeroVector, 0.f);
		SetDirectInput(Arena, Car, FBFInput(1.f, 0.f, false, false, false));
		float MinDist = FLT_MAX;
		int32 Slow = 0, MaxSlow = 0;
		bool bInside = true;
		FString Path;
		for (int32 Tick = 1; Tick <= 240; ++Tick)
		{
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar S;
			BFRS::GetCarState(Arena, Car, S);
			const FBFState C = DirectCarToBF(S);
			MinDist = FMath::Min(MinDist, MeshDist(C.Pos));
			Slow = C.Vel.Size() < 100.f ? Slow + 1 : 0;
			MaxSlow = FMath::Max(MaxSlow, Slow);
			bInside &= C.Pos.Z > 0.f && FMath::Abs(C.Pos.X) < (FMath::Abs(C.Pos.Y) < GoalW && C.Pos.Z < GoalH ? HalfL + GoalD : HalfL);
			if (Tick % 30 == 0) Path += FString::Printf(TEXT(" (%.0f,%.0f,%.0f|%.0f)"), C.Pos.X, C.Pos.Y, C.Pos.Z, C.Vel.Size());
		}
		AddInfo(FString::Printf(TEXT("%s: kleinster Abstand %.1f uu, laengster Stillstand %d Ticks, Weg%s"), *Name, MinDist, MaxSlow, *Path));
		TestTrue(Name + TEXT(": Auto bleibt in der Arena"), bInside);
		TestTrue(FString::Printf(TEXT("%s: Auto versinkt nicht (Abstand %.1f uu > 5)"), *Name, MinDist), MinDist > 5.f);
		TestTrue(FString::Printf(TEXT("%s: Auto haengt nicht fest (%d Ticks < 60)"), *Name, MaxSlow), MaxSlow < 60);
		BFRS::DestroyArena(Arena);
	};
	RunCar(TEXT("Auto Pfostenfuss frontal"), FVector(4000.f, 892.755f, 17.f), FVector2D(1.f, 0.f), 1400.f);
	RunCar(TEXT("Auto Pfostenfuss von aussen schraeg"), FVector(4200.f, 1700.f, 17.f), FVector2D(0.75f, -0.66f), 1400.f);
	RunCar(TEXT("Auto Pfostenfuss von innen schraeg"), FVector(4200.f, 200.f, 17.f), FVector2D(0.8f, 0.6f), 1400.f);
	RunCar(TEXT("Auto entlang der Stirnwand"), FVector(4780.f, 2200.f, 17.f), FVector2D(0.05f, -1.f), 1400.f);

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

// P10d - Restabweichung zwischen 60-Hz- und 120-Hz-Controlupdates messen
// (nur Messung; TickRate bleibt 60, Adapter unveraendert). Direkter
// RocketSim-Lauf mit Input je RS-Tick (120 Hz) gegen Input je zwei
// RS-Ticks (60 Hz, wie der Adapter) bei gleichem Input-Zeitplan; einige
// Aenderungen liegen absichtlich zwischen dem 1/60-Raster (0,06 s Tipp,
// 0,53 s Einsatz).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsRocketSimStepRateReference, TEXT("Blechfussball.RocketSim.StepRateReference"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsRocketSimStepRateReference::RunTest(const FString& Parameters)
{
	struct FRunResult
	{
		bool bOk = false;
		FBFState Car;
		float MaxZ = 0.f;
		float YawDeg = 0.f;
	};
	struct FStepScenario
	{
		FString Name;
		float Duration = 1.f;
		FVector StartPos = FVector(-2000.f, 0.f, BFConfig::CarRestOffset);
		bool bSettle = true;
		TFunction<FBFInput(float)> Plan;
	};
	auto RunDirect = [](const FStepScenario& Scenario, bool bHighRate, FRunResult& Out)
	{
		Out = FRunResult();
		int32 Arena = -1;
		int32 Car = -1;
		FString Err;
		if (!EnsureDirectArena(Arena, Car, Err)) return;
		BFRS::SetCarState(Arena, Car, BFToRSVec(Scenario.StartPos), BFToRSQuat(FQuat::Identity),
			FVector::ZeroVector, FVector::ZeroVector, 100.f);
		const FBFInput Neutral;
		SetDirectInput(Arena, Car, Neutral);
		if (Scenario.bSettle) BFRS::Step(Arena, 60); // 0,5 s am Boden einschwingen
		const int32 NumSteps = FMath::RoundToInt(Scenario.Duration * (bHighRate ? 120.f : 60.f));
		Out.MaxZ = (float)Scenario.StartPos.Z;
		for (int32 StepIdx = 0; StepIdx < NumSteps; ++StepIdx)
		{
			const float T = (float)StepIdx / (bHighRate ? 120.f : 60.f);
			SetDirectInput(Arena, Car, Scenario.Plan.IsSet() ? Scenario.Plan(T) : Neutral);
			BFRS::Step(Arena, bHighRate ? 1 : 2);
			BFRS::FBFRSMappedCar S;
			if (BFRS::GetCarState(Arena, Car, S)) Out.MaxZ = FMath::Max(Out.MaxZ, (float)S.Position.Z);
		}
		BFRS::FBFRSMappedCar Final;
		if (BFRS::GetCarState(Arena, Car, Final))
		{
			Out.bOk = true;
			Out.Car.Pos = RSToBFVec(Final.Position);
			Out.Car.Rot = RSToBFQuat(Final.Rotation);
			Out.Car.Vel = RSToBFVec(Final.Velocity);
			Out.Car.AngVel = RSToBFVec(Final.AngularVelocity);
			const FVector Fwd = Out.Car.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
			Out.YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X));
		}
		BFRS::DestroyArena(Arena);
	};
	auto Measure = [&](const FStepScenario& Scenario, FRunResult& High, FRunResult& Low)
	{
		RunDirect(Scenario, true, High);
		RunDirect(Scenario, false, Low);
		const float PosDiff = (float)(High.Car.Pos - Low.Car.Pos).Size();
		const float VelDiff = (float)(High.Car.Vel - Low.Car.Vel).Size();
		const float RotDiff = FMath::RadiansToDegrees(2.f * FMath::Acos(FMath::Clamp((float)FMath::Abs(High.Car.Rot | Low.Car.Rot), 0.f, 1.f)));
		AddInfo(FString::Printf(TEXT("%s: 120-Hz vs 60-Hz-Update: Pos %.2f uu, Vel %.2f uu/s, Rot %.3f Grad; MaxZ %.2f/%.2f uu; Ende 60Hz (%.1f, %.1f, %.1f) Yaw %.1f Grad, Tempo %.0f"),
			*Scenario.Name, PosDiff, VelDiff, RotDiff, High.MaxZ, Low.MaxZ,
			Low.Car.Pos.X, Low.Car.Pos.Y, Low.Car.Pos.Z, Low.YawDeg, (float)Low.Car.Vel.Size()));
		TestTrue(Scenario.Name + TEXT(": 120-Hz-Lauf ok"), High.bOk);
		TestTrue(Scenario.Name + TEXT(": 60-Hz-Lauf ok"), Low.bOk);
		TestTrue(FString::Printf(TEXT("%s: Restabweichung begrenzt (Pos %.2f <= 100 uu, Vel %.2f <= 80 uu/s, Rot %.2f <= 10 Grad)"),
			*Scenario.Name, PosDiff, VelDiff, RotDiff),
			PosDiff <= 100.f && VelDiff <= 80.f && RotDiff <= 10.f);
	};

	const FVector Ground(-2000.f, 0.f, BFConfig::CarRestOffset);
	const FVector Air(0.f, 0.f, 400.f);
	FRunResult High, Low;

	{
		FStepScenario S; S.Name = TEXT("Sprung 0.055s"); S.Duration = 1.0f; S.StartPos = Ground;
		S.Plan = [](float T) { FBFInput In; In.Jump = T < 0.055f; return In; };
		Measure(S, High, Low);
		TestTrue(TEXT("Sprung 0.055s: hebt ab (MaxZ > Ruhe + 20)"), High.MaxZ > BFConfig::CarRestOffset + 20.f && Low.MaxZ > BFConfig::CarRestOffset + 20.f);
	}
	{
		FStepScenario S; S.Name = TEXT("Sprung 0.105s"); S.Duration = 1.0f; S.StartPos = Ground;
		S.Plan = [](float T) { FBFInput In; In.Jump = T < 0.105f; return In; };
		Measure(S, High, Low);
	}
	{
		FStepScenario S; S.Name = TEXT("Sprung 0.205s"); S.Duration = 1.0f; S.StartPos = Ground;
		S.Plan = [](float T) { FBFInput In; In.Jump = T < 0.205f; return In; };
		Measure(S, High, Low);
	}
	{
		FStepScenario S; S.Name = TEXT("Lenkung ab 0.52s"); S.Duration = 1.2f; S.StartPos = Ground;
		S.Plan = [](float T) { FBFInput In; In.Throttle = 1.f; In.Steer = T >= 0.52f ? 1.f : 0.f; return In; };
		Measure(S, High, Low);
		TestTrue(TEXT("Lenkung: 60-Hz-Lauf dreht (Yaw > 5 Grad)"), Low.YawDeg > 5.f);
	}
	{
		FStepScenario S; S.Name = TEXT("Boost ab 0.52s"); S.Duration = 1.0f; S.StartPos = Ground;
		S.Plan = [](float T) { FBFInput In; In.Throttle = 1.f; In.Boost = T >= 0.52f; return In; };
		Measure(S, High, Low);
		TestTrue(TEXT("Boost: 60-Hz-Lauf schneller als 1000 uu/s"), Low.Car.Vel.Size() > 1000.f);
	}
	{
		FStepScenario S; S.Name = TEXT("Powerslide ab 0.52s"); S.Duration = 1.2f; S.StartPos = Ground;
		S.Plan = [](float T) { FBFInput In; In.Throttle = 1.f; In.Steer = T >= 0.52f ? 1.f : 0.f; In.Drift = T >= 0.52f && T < 0.90f; return In; };
		Measure(S, High, Low);
		TestTrue(TEXT("Powerslide: 60-Hz-Lauf dreht (Yaw > 5 Grad)"), Low.YawDeg > 5.f);
	}
	{
		FStepScenario S; S.Name = TEXT("Air-Roll ab 0.22s"); S.Duration = 0.6f; S.StartPos = Air; S.bSettle = false;
		S.Plan = [](float T) { FBFInput In; In.Roll = T >= 0.22f ? 1.f : 0.f; return In; };
		Measure(S, High, Low);
		const FVector Right = Low.Car.Rot.RotateVector(FVector(0.f, 1.f, 0.f));
		TestTrue(TEXT("Air-Roll: rechte Seite tiefer (Right.Z < -0.05)"), Right.Z < -0.05f);
	}
	return true;
}

// P10e - Powerslide: Adapter-Drift (bool) gegen direkten RocketSim-Lauf mit
// demselben Input-Zeitplan (Vollgas, dann Steer+Drift an, dann loslassen).
// Zustand (Pos/Vel/AngVel/Rot) an jedem 2-Tick-Zeitpunkt verglichen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsRocketSimAdapterPowerslide, TEXT("Blechfussball.Adapter.PowerslideReference"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsRocketSimAdapterPowerslide::RunTest(const FString& Parameters)
{
	const FVector StartPos(-2000.f, 0.f, BFConfig::CarRestOffset);
	const FVector BallPos(0.f, 2500.f, 93.25f); // abseits der Fahrbahn
	const int32 NumSamples = 120; // 2 s
	auto InputAt = [](int32 SampleIdx, bool bDrift) -> FBFInput
	{
		FBFInput In;
		In.Throttle = 1.f;
		if (SampleIdx >= 60 && SampleIdx < 96)
		{
			In.Steer = 1.f;
			In.Drift = bDrift;
		}
		return In;
	};
	auto YawOf = [](const FQuat& Rot) -> float
	{
		const FVector Fwd = Rot.RotateVector(FVector(1.f, 0.f, 0.f));
		return FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X));
	};

	int32 Arena = -1;
	int32 DirectCar = -1;
	FString Err;
	if (!TestTrue(TEXT("direkte Arena"), EnsureDirectArena(Arena, DirectCar, Err))) { AddInfo(TEXT("PowerslideReference: Arena-Fehler: ") + Err); return false; }
	FBFPhysicsRocketSim Phys;
	if (!TestTrue(TEXT("Adapter"), EnsureAdapter(Phys, Err)))
	{
		AddInfo(TEXT("PowerslideReference: Adapter-Fehler: ") + Err);
		BFRS::DestroyArena(Arena);
		return false;
	}
	// Autos und Ball identisch setzen (Ball weit neben der Fahrbahn).
	BFRS::SetCarState(Arena, DirectCar, BFToRSVec(StartPos), BFToRSQuat(FQuat::Identity), FVector::ZeroVector, FVector::ZeroVector, 100.f);
	FBFPhysCarState CarIn;
	CarIn.Slot = 0; CarIn.Team = 0; CarIn.Pos = StartPos; CarIn.Rot = FQuat::Identity;
	CarIn.Vel = FVector::ZeroVector; CarIn.AngVel = FVector::ZeroVector; CarIn.Boost = 100.f;
	TestTrue(TEXT("Adapter-Auto gesetzt"), Phys.SetCarState(0, CarIn));
	BFRS::SetBallState(Arena, BFToRSVec(BallPos), BFToRSQuat(FQuat::Identity), FVector::ZeroVector, FVector::ZeroVector);
	FBFPhysBallState BallIn;
	BallIn.Pos = BallPos; BallIn.Rot = FQuat::Identity; BallIn.Vel = FVector::ZeroVector; BallIn.AngVel = FVector::ZeroVector;
	TestTrue(TEXT("Adapter-Ball gesetzt"), Phys.SetBallState(BallIn));

	bool bOk = true;
	FFirstDivergence First;
	float YawAccel = 0.f, YawDrift = 0.f, YawEnd = 0.f, LateralPeak = 0.f, SpeedPeak = 0.f;
	for (int32 Sample = 1; Sample <= NumSamples; ++Sample)
	{
		const FBFInput In = InputAt(Sample - 1, true);
		SetDirectInput(Arena, DirectCar, In);
		Phys.SetCarInput(0, In);
		BFRS::Step(Arena, 1);
		BFRS::Step(Arena, 1);
		Phys.Step(1.f / 60.f);
		BFRS::FBFRSMappedCar DirectCarState;
		FBFPhysCarState AdapterCarState;
		if (!BFRS::GetCarState(Arena, DirectCar, DirectCarState) || !Phys.GetCarState(0, AdapterCarState))
		{
			bOk = false;
			break;
		}
		const FBFState DC = DirectCarToBF(DirectCarState);
		CompareStates(TEXT("Car"), DC, AdapterCarToBF(AdapterCarState), Sample * 2, First, bOk);
		// Kennzahlen aus dem direkten Lauf.
		const float Yaw = YawOf(DC.Rot);
		if (Sample == 60) YawAccel = Yaw;
		if (Sample == 96) YawDrift = Yaw;
		if (Sample == 120) YawEnd = Yaw;
		SpeedPeak = FMath::Max(SpeedPeak, (float)DC.Vel.Size());
		if (Sample > 60 && Sample <= 96)
		{
			const FVector Right = DC.Rot.RotateVector(FVector(0.f, 1.f, 0.f));
			LateralPeak = FMath::Max(LateralPeak, FMath::Abs((float)FVector::DotProduct(DC.Vel, Right)));
		}
	}
	AddInfo(FString::Printf(TEXT("Powerslide (Drift an): Yaw nach Beschleunigung %.1f Grad, Ende Drift %.1f Grad, Ende Lauf %.1f Grad; Querdrift max %.0f uu/s; Tempo max %.0f"),
		YawAccel, YawDrift, YawEnd, LateralPeak, SpeedPeak));
	ReportDivergence(*this, TEXT("Powerslide (Drift an)"), First, bOk);
	TestTrue(TEXT("Adapter = direkter BFRS-Lauf (Drift an)"), bOk);
	TestTrue(TEXT("Powerslide: waehrend Drift dreht das Auto (Yaw-Aenderung > 10 Grad)"), FMath::Abs(YawDrift - YawAccel) > 10.f);
	TestTrue(TEXT("Powerslide: Querbewegung messbar (max Querdrift > 30 uu/s)"), LateralPeak > 30.f);
	BFRS::DestroyArena(Arena);

	// Vergleichslauf ohne Drift (nur Adapter, gleicher Start und Zeitplan):
	// Drift muss das Fahrverhalten messbar aendern.
	FBFPhysicsRocketSim PhysNoDrift;
	if (!TestTrue(TEXT("Adapter ohne Drift"), EnsureAdapter(PhysNoDrift, Err)))
	{
		AddInfo(TEXT("PowerslideReference: Adapter-Fehler (ohne Drift): ") + Err);
		return false;
	}
	TestTrue(TEXT("Adapter-Auto ohne Drift gesetzt"), PhysNoDrift.SetCarState(0, CarIn));
	TestTrue(TEXT("Adapter-Ball ohne Drift gesetzt"), PhysNoDrift.SetBallState(BallIn));
	float YawAccel2 = 0.f, YawNoDrift = 0.f;
	for (int32 Sample = 1; Sample <= 96; ++Sample)
	{
		PhysNoDrift.SetCarInput(0, InputAt(Sample - 1, false));
		PhysNoDrift.Step(1.f / 60.f);
		FBFPhysCarState S;
		if (!PhysNoDrift.GetCarState(0, S)) break;
		if (Sample == 60) YawAccel2 = YawOf(S.Rot);
		if (Sample == 96) YawNoDrift = YawOf(S.Rot);
	}
	AddInfo(FString::Printf(TEXT("Powerslide (ohne Drift): Yaw nach Beschleunigung %.1f Grad, Ende Lenkung %.1f Grad; Drift aendert Yaw um %.1f Grad"),
		YawAccel2, YawNoDrift, YawDrift - YawNoDrift));
	TestTrue(TEXT("Drift aendert das Giermass (Drift vs ohne Drift > 2 Grad)"), FMath::Abs(YawDrift - YawNoDrift) > 2.f);
	return true;
}

// P10h - Drall: physikalischer Ball-Spin im RocketSim-Zweig und Adapter.
// Geprueft: Drehsinn aller Achsen (+/-X/Y/Z), Quaternion-Integration,
// Drall-Cap 6 rad/s, Rollen ohne Schlupf, Drall mit Wand-/Bodenkontakt und
// Reset nach Anstoss; je Szene Adapter = direkter BFRS-Lauf (tickweise).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicsRocketSimSpinReference, TEXT("Blechfussball.RocketSim.SpinReference"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFPhysicsRocketSimSpinReference::RunTest(const FString& Parameters)
{
	struct FSpinRun
	{
		bool bStatesOk = true;
		FFirstDivergence First;
		FBFState FinalBall;
		float MaxAngVel = 0.f;
		float MaxAngVelDiff = 0.f; // groesste Aenderung von |AngVel| gegen den Startwert
	};
	auto RunSpin = [&](const FVector& StartPos, const FVector& StartVel, const FVector& StartAngVel, int32 NumSamples, FSpinRun& Out) -> void
	{
		Out = FSpinRun();
		int32 Arena = -1;
		int32 DirectCar = -1;
		FString Err;
		if (!EnsureDirectArena(Arena, DirectCar, Err))
		{
			Out.bStatesOk = false;
			AddInfo(TEXT("SpinReference: Arena-Fehler: ") + Err);
			return;
		}
		FBFPhysicsRocketSim Phys;
		if (!EnsureAdapter(Phys, Err))
		{
			Out.bStatesOk = false;
			BFRS::DestroyArena(Arena);
			AddInfo(TEXT("SpinReference: Adapter-Fehler: ") + Err);
			return;
		}
		// Auto parken, Ball identisch setzen.
		const FVector CarPark(-4000.f, 0.f, BFConfig::CarRestOffset);
		BFRS::SetCarState(Arena, DirectCar, BFToRSVec(CarPark), BFToRSQuat(FQuat::Identity), FVector::ZeroVector, FVector::ZeroVector, 0.f);
		FBFPhysCarState CarIn;
		CarIn.Slot = 0; CarIn.Team = 0; CarIn.Pos = CarPark; CarIn.Rot = FQuat::Identity;
		CarIn.Vel = FVector::ZeroVector; CarIn.AngVel = FVector::ZeroVector; CarIn.Boost = 0.f;
		Phys.SetCarState(0, CarIn);
		BFRS::SetBallState(Arena, BFToRSVec(StartPos), BFToRSQuat(FQuat::Identity), BFToRSVec(StartVel), BFToRSVec(StartAngVel));
		FBFPhysBallState BallIn;
		BallIn.Pos = StartPos; BallIn.Rot = FQuat::Identity; BallIn.Vel = StartVel; BallIn.AngVel = StartAngVel;
		Phys.SetBallState(BallIn);
		const FBFInput Neutral;
		SetDirectInput(Arena, DirectCar, Neutral);
		Phys.SetCarInput(0, Neutral);
		Out.FinalBall = FBFState{ StartPos, FQuat::Identity, StartVel, StartAngVel };
		for (int32 Sample = 1; Sample <= NumSamples; ++Sample)
		{
			BFRS::Step(Arena, 1);
			BFRS::Step(Arena, 1);
			Phys.Step(1.f / 60.f);
			BFRS::FBFRSMappedCar DirectCarState;
			BFRS::FBFRSBall DirectBallState;
			FBFPhysCarState AdapterCarState;
			FBFPhysBallState AdapterBallState;
			if (!BFRS::GetCarState(Arena, DirectCar, DirectCarState) || !BFRS::GetBallState(Arena, DirectBallState)
				|| !Phys.GetCarState(0, AdapterCarState) || !Phys.GetBallState(AdapterBallState))
			{
				Out.bStatesOk = false;
				break;
			}
			const int32 RsTick = Sample * 2;
			CompareStates(TEXT("Car"), DirectCarToBF(DirectCarState), AdapterCarToBF(AdapterCarState), RsTick, Out.First, Out.bStatesOk);
			const FBFState DB = DirectBallToBF(DirectBallState);
			CompareStates(TEXT("Ball"), DB, AdapterBallToBF(AdapterBallState), RsTick, Out.First, Out.bStatesOk);
			Out.MaxAngVel = FMath::Max(Out.MaxAngVel, (float)DB.AngVel.Size());
			Out.MaxAngVelDiff = FMath::Max(Out.MaxAngVelDiff, (float)(DB.AngVel - StartAngVel).Size());
			Out.FinalBall = DB;
		}
		BFRS::DestroyArena(Arena);
	};
	auto AxisOf = [](const FBFState& S, const FVector& LocalAxis) { return S.Rot.RotateVector(LocalAxis); };

	const FVector AirPos(0.f, 0.f, 600.f);
	FSpinRun R;

	// 1) Drall um jede Achse in beide Richtungen (Freiflug, 0,5 s, 4 rad/s).
	struct FSpinDir { FString Name; FVector AngVel; FVector LocalAxis; FVector ExpectSign; };
	const FSpinDir Dirs[] = {
		{ TEXT("Drall +Z"), FVector(0.f, 0.f, 4.f), FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f) },
		{ TEXT("Drall -Z"), FVector(0.f, 0.f, -4.f), FVector(1.f, 0.f, 0.f), FVector(0.f, -1.f, 0.f) },
		{ TEXT("Drall +X"), FVector(4.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f) },
		{ TEXT("Drall -X"), FVector(-4.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, -1.f) },
		{ TEXT("Drall +Y"), FVector(0.f, 4.f, 0.f), FVector(0.f, 0.f, 1.f), FVector(1.f, 0.f, 0.f) },
		{ TEXT("Drall -Y"), FVector(0.f, -4.f, 0.f), FVector(0.f, 0.f, 1.f), FVector(-1.f, 0.f, 0.f) } };
	for (const FSpinDir& D : Dirs)
	{
		RunSpin(AirPos, FVector::ZeroVector, D.AngVel, 30, R);
		const FVector Axis = AxisOf(R.FinalBall, D.LocalAxis);
		const float Dot = (float)FVector::DotProduct(Axis, D.ExpectSign);
		const float AngleDeg = FMath::RadiansToDegrees(2.f * FMath::Acos(FMath::Clamp((float)FMath::Abs(R.FinalBall.Rot | FQuat::Identity), 0.f, 1.f)));
		AddInfo(FString::Printf(TEXT("%s: |w|max=%.3f, End w=(%.2f, %.2f, %.2f), Achsprojektion=%.3f, Drehwinkel=%.1f Grad"),
			*D.Name, R.MaxAngVel, R.FinalBall.AngVel.X, R.FinalBall.AngVel.Y, R.FinalBall.AngVel.Z, Dot, AngleDeg));
		TestTrue(D.Name + TEXT(": Drehsinn stimmt (Achsprojektion > 0,25)"), Dot > 0.25f);
		TestTrue(D.Name + TEXT(": Quaternion gedreht (Winkel > 20 Grad)"), AngleDeg > 20.f);
		TestTrue(D.Name + TEXT(": Drall bleibt erhalten (2 < |w| <= 6,01 rad/s)"), R.FinalBall.AngVel.Size() > 2.f && R.MaxAngVel <= BFConfig::BallMaxAngSpeed + 0.01f);
		ReportDivergence(*this, D.Name, R.First, R.bStatesOk);
	}

	// 2) Cap: Start 10 rad/s um +X -> RocketSim begrenzt auf BALL_MAX_ANG_SPEED 6.
	RunSpin(AirPos, FVector::ZeroVector, FVector(10.f, 0.f, 0.f), 6, R);
	AddInfo(FString::Printf(TEXT("Drall-Cap (Start 10 rad/s +X): |w|max=%.3f, End w=(%.2f, %.2f, %.2f)"), R.MaxAngVel, R.FinalBall.AngVel.X, R.FinalBall.AngVel.Y, R.FinalBall.AngVel.Z));
	TestTrue(FString::Printf(TEXT("Drall-Cap: |AngVel| <= 6,01 rad/s (max %.3f)"), R.MaxAngVel), R.MaxAngVel <= BFConfig::BallMaxAngSpeed + 0.01f && R.MaxAngVel > 1.f);
	TestTrue(TEXT("Drall-Cap: Richtung bleibt +X"), R.FinalBall.AngVel.X > 0.f && FMath::Abs(R.FinalBall.AngVel.Y) < 0.05f && FMath::Abs(R.FinalBall.AngVel.Z) < 0.05f);
	ReportDivergence(*this, TEXT("Drall-Cap"), R.First, R.bStatesOk);

	// 3) Rollen ohne Schlupf (Boden): +X -> AngVel +Y, +Y -> AngVel -X.
	//    Rollbedingung v = R * (AngVel x Z).
	{
		RunSpin(FVector(0.f, 0.f, 93.15f), FVector(500.f, 0.f, 0.f), FVector::ZeroVector, 36, R);
		const FVector RollVel = R.FinalBall.AngVel.Cross(FVector(0.f, 0.f, 1.f)) * BFConfig::BallRadius;
		const float Slip = (float)FVector::DotProduct(R.FinalBall.Vel - RollVel, FVector(1.f, 0.f, 0.f));
		AddInfo(FString::Printf(TEXT("Rollen +X: Vel=(%.1f, %.1f, %.1f) AngVel=(%.2f, %.2f, %.2f) Soll v_x=R*w_y=%.1f Schlupf=%.1f"),
			R.FinalBall.Vel.X, R.FinalBall.Vel.Y, R.FinalBall.Vel.Z, R.FinalBall.AngVel.X, R.FinalBall.AngVel.Y, R.FinalBall.AngVel.Z, RollVel.X, Slip));
		TestTrue(TEXT("Rollen +X: AngVel.Y positiv (> 0,5 rad/s)"), R.FinalBall.AngVel.Y > 0.5f);
		TestTrue(TEXT("Rollen +X: ohne Schlupf (|Schlupf| < 100 uu/s)"), FMath::Abs(Slip) < 100.f);
		ReportDivergence(*this, TEXT("Rollen +X"), R.First, R.bStatesOk);
	}
	{
		RunSpin(FVector(0.f, 0.f, 93.15f), FVector(0.f, 500.f, 0.f), FVector::ZeroVector, 36, R);
		AddInfo(FString::Printf(TEXT("Rollen +Y: Vel=(%.1f, %.1f, %.1f) AngVel=(%.2f, %.2f, %.2f)"),
			R.FinalBall.Vel.X, R.FinalBall.Vel.Y, R.FinalBall.Vel.Z, R.FinalBall.AngVel.X, R.FinalBall.AngVel.Y, R.FinalBall.AngVel.Z));
		TestTrue(TEXT("Rollen +Y: AngVel.X negativ (< -0,5 rad/s)"), R.FinalBall.AngVel.X < -0.5f);
		ReportDivergence(*this, TEXT("Rollen +Y"), R.First, R.bStatesOk);
	}
	{
		// Gesetzter Drall +Y am Boden rollt den Ball in +X (Gegenprobe).
		RunSpin(FVector(0.f, 0.f, 93.15f), FVector::ZeroVector, FVector(0.f, 4.f, 0.f), 36, R);
		AddInfo(FString::Printf(TEXT("Drall +Y am Boden: Vel=(%.1f, %.1f, %.1f) AngVel=(%.2f, %.2f, %.2f)"),
			R.FinalBall.Vel.X, R.FinalBall.Vel.Y, R.FinalBall.Vel.Z, R.FinalBall.AngVel.X, R.FinalBall.AngVel.Y, R.FinalBall.AngVel.Z));
		TestTrue(TEXT("Drall +Y am Boden: rollt in +X (v_x > 50 uu/s)"), R.FinalBall.Vel.X > 50.f);
		ReportDivergence(*this, TEXT("Drall +Y am Boden"), R.First, R.bStatesOk);
	}

	// 4) Schuss mit Drall gegen Stirnwand/Boden (ohne Tor: Y = 1500): Drall
	//    aendert sich am Kontakt, Cap bleibt, Adapter = direkt.
	{
		const FVector StartAngVel(0.f, 3.f, 0.5f);
		RunSpin(FVector(2500.f, 1500.f, 300.f), FVector(3000.f, 0.f, 0.f), StartAngVel, 60, R);
		AddInfo(FString::Printf(TEXT("Wand/Boden mit Drall: End Vel=(%.0f, %.0f, %.0f) AngVel=(%.2f, %.2f, %.2f) |w|max=%.3f Aenderung=%.2f"),
			R.FinalBall.Vel.X, R.FinalBall.Vel.Y, R.FinalBall.Vel.Z, R.FinalBall.AngVel.X, R.FinalBall.AngVel.Y, R.FinalBall.AngVel.Z, R.MaxAngVel, R.MaxAngVelDiff));
		TestTrue(FString::Printf(TEXT("Wand/Boden mit Drall: Drall aendert sich (> 0,1; Aenderung %.2f)"), R.MaxAngVelDiff), R.MaxAngVelDiff > 0.1f);
		TestTrue(TEXT("Wand/Boden mit Drall: Cap eingehalten"), R.MaxAngVel <= BFConfig::BallMaxAngSpeed + 0.01f);
		TestTrue(TEXT("Wand/Boden mit Drall: Endzustand endlich"), !FMath::IsNaN(R.FinalBall.Vel.X) && !FMath::IsNaN(R.FinalBall.AngVel.Z));
		ReportDivergence(*this, TEXT("Wand/Boden mit Drall"), R.First, R.bStatesOk);
	}

	// 5) Reset nach Anstoss: Adapter ResetKickoff setzt Drall und Drehung zurueck.
	{
		FBFPhysicsRocketSim Phys;
		FString Err;
		if (TestTrue(TEXT("Reset: Adapter"), EnsureAdapter(Phys, Err)))
		{
			FBFPhysBallState BallIn;
			BallIn.Pos = FVector(0.f, 0.f, 600.f); BallIn.Rot = FQuat::Identity;
			BallIn.Vel = FVector(200.f, 0.f, 0.f); BallIn.AngVel = FVector(2.f, 3.f, 4.f);
			TestTrue(TEXT("Reset: Ball mit Drall gesetzt"), Phys.SetBallState(BallIn));
			Phys.Step(1.f / 60.f);
			FBFPhysBallState Spinning;
			TestTrue(TEXT("Reset: Drall vor Reset vorhanden"), Phys.GetBallState(Spinning) && Spinning.AngVel.Size() > 1.f);
			const FVector DrallVorher = Spinning.AngVel;
			TArray<FBFPhysCarState> NoCars;
			FBFPhysBallState Kickoff;
			Kickoff.Pos = FVector(0.f, 0.f, 93.25f); Kickoff.Rot = FQuat::Identity;
			Kickoff.Vel = FVector::ZeroVector; Kickoff.AngVel = FVector::ZeroVector;
			Phys.ResetKickoff(NoCars, Kickoff);
			FBFPhysBallState Reset;
			TestTrue(TEXT("Reset: Zustand lesbar"), Phys.GetBallState(Reset));
			const float ResetRotDot = FMath::Abs((float)(Reset.Rot | FQuat::Identity));
			AddInfo(FString::Printf(TEXT("Reset nach Anstoss: Drall vorher=(%.1f, %.1f, %.1f) nachher |w|=%.4f, Rot-Dot=%.4f"),
				DrallVorher.X, DrallVorher.Y, DrallVorher.Z, Reset.AngVel.Size(), ResetRotDot));
			TestTrue(TEXT("Reset nach Anstoss: AngVel 0"), Reset.AngVel.Size() < 0.02f);
			TestTrue(TEXT("Reset nach Anstoss: Rot Identity"), ResetRotDot > 0.9999f);
			// 0,25 s stehen lassen: kein Drall entsteht von selbst.
			for (int32 i = 0; i < 30; ++i) Phys.Step(1.f / 120.f);
			FBFPhysBallState After;
			if (Phys.GetBallState(After))
			{
				AddInfo(FString::Printf(TEXT("Reset nach Anstoss: 0,25 s spaeter |w|=%.4f, Pos=(%.2f, %.2f, %.2f)"),
					After.AngVel.Size(), After.Pos.X, After.Pos.Y, After.Pos.Z));
				TestTrue(TEXT("Reset nach Anstoss: bleibt ohne Drall (|w| < 0,1)"), After.AngVel.Size() < 0.1f);
			}
		}
	}
	return true;
}
