// P11-1: Ballkamera (BFCameraRig.h) - Raster wie in der Referenz
// .ai/plan/p11/kamera_regel.js (Funktion neu): 16:9, D=650, H=303.6, FOV=80.5,
// Auto ueber das Feld inkl. Waende/Decke/runde Ecken, Ball ueber Boden..Decke.
// Abnahme: Auto >= 99 %, beide >= 90 %, Abstand nie < 200. Sichtbarkeit mit
// Toleranz 0.95 fuer das Auto wie in der Referenz, 1.0 fuer den Ball.
// Dazu Zeitverlauf "Ball fliegt mit 1000 uu/s ueber das Auto" bei 60 und
// 144 FPS (Gierrate <= 400 deg/s, Glaettung wie im Pawn: 1-exp(-10*dt),
// einzeln fuer Gier/Hoehenwinkel/Abstand) sowie Randfaelle: Ball senkrecht
// ueber dem Auto (Auto-Vorrang, Gier halten), Winkel-Wrap ueber +-180 deg,
// stufenlose Autokamera-Klemmung. Weltfrei, nur BFCameraRig.
#include "../BFCameraRig.h"
#include "../BFProfile.h"
#include "Misc/AutomationTest.h"

namespace
{
	constexpr float TestDistance = 650.f;
	constexpr float TestHeight = 303.6f;
	constexpr float TestFov = 80.5f;
	constexpr float TestAspect = 16.f / 9.f;

	bool IsVisible(const BFCameraRig::FBallCameraResult& Result, const FVector& Target, float Tol)
	{
		FVector2D UV;
		if (!BFCameraRig::TryProject(Result.Position, Result.YawDeg, Result.PitchDeg,
			TestFov, TestAspect, Target, UV))
		{
			return false;
		}
		return FMath::Abs(UV.X) <= Tol && FMath::Abs(UV.Y) <= Tol;
	}

	bool IsVisibleLook(const BFCameraRig::FBallCameraResult& Result, const FVector& Target, float Tol)
	{
		FVector2D UV;
		// Laufzeit: Position lokal an der Wand, Blickorientierung aber
		// aufrecht in Welt-oben (die Wand darf nicht wie der Boden wirken).
		if (!BFCameraRig::TryProjectLook(Result.Position, Result.LookDir, FVector::UpVector,
			TestFov, TestAspect, Target, UV))
		{
			return false;
		}
		return FMath::Abs(UV.X) <= Tol && FMath::Abs(UV.Y) <= Tol;
	}

	float CarAngleDeg(const BFCameraRig::FBallCameraResult& Result, const FVector& Car)
	{
		const FVector ToCar = (Car - Result.Position).GetSafeNormal();
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Result.LookDir, ToCar), -1.f, 1.f)));
	}

	bool CheckWallTrajectory(const FVector& BallPos, const FVector& CarUp, float Fps)
	{
		const float Dt = 1.f / Fps;
		BFCameraRig::FBallCameraSmoothed State;
		FVector PrevPosition;
		bool bFirst = true;
		float MaxYawRate = 0.f, MaxStep = 0.f, PrevYaw = 0.f;
		for (float X = -2000.f; X <= 2000.f + 1e-4f; X += 1000.f * Dt)
		{
			const FVector Car(X, BFConfig::FieldHalfWidth - 17.f, 623.7f); // P13: Wand bei 4096
			const auto Desired = BFCameraRig::ComputeBallCamera(Car, BallPos,
				TestDistance, TestHeight, TestFov, TestAspect, CarUp, true);
			const bool bHold = Desired.HorizontalDist < 150.f;
			const bool bFirstState = !State.bValid;
			BFCameraRig::SmoothBallCamera(State, Desired, Dt, bHold);
			const FVector Position = BFCameraRig::SmoothedCameraPosition(Desired.Focus, State);
			if (!BFCameraRig::InsideBallCamVolume(Position, Desired.Focus)) return false;
			if (!bFirst)
			{
				MaxStep = FMath::Max(MaxStep, (Position - PrevPosition).Size());
				if (!bFirstState)
				{
					MaxYawRate = FMath::Max(MaxYawRate,
						FMath::Abs(BFCameraRig::WrapAngleDeg(State.YawDeg - PrevYaw)) / Dt);
				}
			}
			bFirst = false;
			PrevPosition = Position;
			PrevYaw = State.YawDeg;
		}
		return MaxYawRate <= 400.f + 1e-3f && MaxStep <= 60.f;
	}

	// Ball auf gerader Bahn (1000 uu/s, Y=250, Z=500) ueber ein Auto im
	// Freien: Gierrate des geglaetteten Zustands muss <= 400 deg/s bleiben.
	bool CheckYawRate(float Fps)
	{
		const float Dt = 1.f / Fps;
		const FVector Car(0.f, 0.f, 40.7f);
		BFCameraRig::FBallCameraSmoothed State;
		float PrevYaw = 0.f;
		float MaxRate = 0.f;
		float PrevX = -2500.f;
		for (float X = -2500.f; X <= 2500.f; X += 1000.f * Dt)
		{
			const FVector Ball(X, 250.f, 500.f);
			const auto Desired = BFCameraRig::ComputeBallCamera(Car, Ball,
				TestDistance, TestHeight, TestFov, TestAspect);
			const bool bHoldYaw = BFCameraRig::Hypot(Ball.X - Car.X, Ball.Y - Car.Y) < 150.f;
			const bool bFirst = !State.bValid;
			BFCameraRig::SmoothBallCamera(State, Desired, Dt, bHoldYaw);
			if (!bFirst)
			{
				MaxRate = FMath::Max(MaxRate,
					FMath::Abs(BFCameraRig::WrapAngleDeg(State.YawDeg - PrevYaw)) / Dt);
			}
			PrevYaw = State.YawDeg;
			(void)PrevX; PrevX = X;
		}
		return MaxRate <= 400.f + 1e-3f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraRigBallCamFraming, TEXT("Blechfussball.Camera.BallCamFraming"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraRigBallCamFraming::RunTest(const FString& Parameters)
{
	// --- Raster wie Referenz, P13 Originalmass (Faktor 1,0; P11-6 hatte 1,15;
	// inkl. der InsideArena-Raender 30/60, damit die Eckfilterung dieselbe bleibt) ---
	int64 Total = 0, CarVisible = 0, BothVisible = 0;
	float MinLength = FLT_MAX;
	for (float X = -5000.f; X <= 5000.f; X += 500.f)
		for (float Y = -3950.f; Y <= 3950.f; Y += 494.f)
			for (const float Cz : { 40.7f, 400.f, 1000.f, 1700.f })
				for (float Bx = -5000.f; Bx <= 5000.f; Bx += 1000.f)
					for (float By = -3900.f; By <= 3900.f; By += 975.f)
						for (const float Bz : { 93.f, 400.f, 900.f, 1500.f, 1900.f })
						{
							const FVector Car(X, Y, Cz);
							const FVector Ball(Bx, By, Bz);
							if (!BFCameraRig::InsideArena(Car, 30.f * BFConfig::ArenaHorizontalScale) || !BFCameraRig::InsideArena(Ball, 60.f * BFConfig::ArenaHorizontalScale)) continue;
							if (BFCameraRig::Hypot(X - Bx, Y - By) < 150.f) continue;
							const auto Result = BFCameraRig::ComputeBallCamera(Car, Ball,
								TestDistance, TestHeight, TestFov, TestAspect);
							++Total;
							MinLength = FMath::Min(MinLength, Result.Length);
							const bool bCar = IsVisible(Result, Car, 0.95f);
							const bool bBall = IsVisible(Result, Ball, 1.0f);
							if (bCar) ++CarVisible;
							if (bCar && bBall) ++BothVisible;
						}
	// P14: 45-Grad-Ecken mit Uebergangsrunden verkleinern die Eckflaeche gegenueber
	// dem Viertelkreis (P13: 621480) -> 588040 gueltige Stellungen.
	TestTrue(FString::Printf(TEXT("Raster deckt die Referenz ab (588040 Stellungen P14, erhalten %lld)"), Total), Total == (int64)588040);
	const float CarPct = Total > 0 ? 100.f * CarVisible / (float)Total : 0.f;
	const float BothPct = Total > 0 ? 100.f * BothVisible / (float)Total : 0.f;
	AddInfo(FString::Printf(TEXT("Raster: Stellungen %lld, Auto %.2f %% (%lld), beide %.2f %% (%lld), kleinster Abstand %.2f"), Total, CarPct, CarVisible, BothPct, BothVisible, MinLength));
	TestTrue(FString::Printf(TEXT("Auto im Bild >= 99 %% (%.2f %%, %lld/%lld)"), CarPct, CarVisible, Total), CarPct >= 99.f);
	TestTrue(FString::Printf(TEXT("Auto und Ball im Bild >= 90 %% (%.2f %%, %lld/%lld)"), BothPct, BothVisible, Total), BothPct >= 90.f);
	TestTrue(FString::Printf(TEXT("Abstand nie < 200 (Minimum %.2f)"), MinLength), MinLength >= 199.9f);

	// --- Zeitverlauf: Ball 1000 uu/s ueber das Auto ---
	TestTrue(TEXT("Gierrate <= 400 deg/s bei 60 FPS"), CheckYawRate(60.f));
	TestTrue(TEXT("Gierrate <= 400 deg/s bei 144 FPS"), CheckYawRate(144.f));

	// --- Randfall: Ball fast senkrecht ueber dem Auto ---
	{
		const FVector Car(0.f, 0.f, 40.7f);
		const FVector Ball(10.f, 0.f, 1500.f);
		const auto Result = BFCameraRig::ComputeBallCamera(Car, Ball,
			TestDistance, TestHeight, TestFov, TestAspect);
		TestTrue(TEXT("Senkrecht ueber dem Auto: Abstand >= 200"), Result.Length >= 199.9f);
		TestTrue(TEXT("Senkrecht ueber dem Auto: Kamera in der Arena"), BFCameraRig::InsideArena(Result.Position));
		TestTrue(TEXT("Senkrecht ueber dem Auto: Auto-Vorrang (Auto im Bild)"), IsVisible(Result, Car, 0.95f));
		{
			const FVector ToCar = (Car - Result.Position).GetSafeNormal();
			const float CarOff = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Result.LookDir, ToCar), -1.f, 1.f)));
			TestTrue(FString::Printf(TEXT("Senkrecht ueber dem Auto: Blickklemmung um das Auto (Winkel %.2f <= K %.2f)"), CarOff, Result.PitchClampDeg),
				CarOff <= Result.PitchClampDeg + 0.02f);
		}
	}

	// --- Glaettung: kurzester Winkelweg ueber +-180 deg ---
	{
		BFCameraRig::FBallCameraSmoothed State;
		BFCameraRig::FBallCameraResult Desired;
		Desired.YawDeg = 170.f; Desired.ElevationDeg = 20.f; Desired.Length = 700.f;
		BFCameraRig::SmoothBallCamera(State, Desired, 1.f / 60.f, false);
		Desired.YawDeg = -170.f;
		BFCameraRig::SmoothBallCamera(State, Desired, 1.f / 60.f, false);
		TestTrue(TEXT("Gier geht ueber 180 statt durch 0"), State.YawDeg > 170.f || State.YawDeg < -170.f);
		TestTrue(TEXT("Gier bleibt in (-180, 180]"), State.YawDeg > -180.f && State.YawDeg <= 180.f);
	}

	// --- Gier halten bei horizontalem Ballabstand < 150 ---
	{
		BFCameraRig::FBallCameraSmoothed State;
		BFCameraRig::FBallCameraResult Desired;
		Desired.YawDeg = 30.f; Desired.ElevationDeg = 20.f; Desired.Length = 700.f;
		BFCameraRig::SmoothBallCamera(State, Desired, 1.f / 60.f, false);
		Desired.YawDeg = -120.f;
		BFCameraRig::SmoothBallCamera(State, Desired, 1.f / 60.f, true);
		TestTrue(TEXT("Gier gehalten bei < 150 uu Ballabstand"), FMath::Abs(State.YawDeg - 30.f) < 1e-4f);
	}

	// --- Autokamera: stufenlose Klemmung, Position in der Arena ---
	{
		const FVector Center(5000.f, 0.f, 40.f); // P13: 120 uu vor der Wand (5120)
		const FVector Fwd(1.f, 0.f, 0.f);
		const FVector Pos = BFCameraRig::ComputeCarCameraPosition(Center, Fwd,
			TestDistance, TestHeight);
		TestTrue(TEXT("Autokamera an der Wand: Abstand > 0"), (Pos - Center).Size() > 1.f);
		TestTrue(TEXT("Autokamera an der Wand: Position in der Arena"), BFCameraRig::InsideArena(Pos));
		TestTrue(TEXT("Autokamera an der Wand: Abstand <= hypot(D,H)"), (Pos - Center).Size() <= BFCameraRig::Hypot(TestDistance, TestHeight) + 1e-3f);
		// Freies Feld: voller Abstand, kein Stufenwert.
		const FVector Free = BFCameraRig::ComputeCarCameraPosition(FVector(0.f, 0.f, 40.f), Fwd,
			TestDistance, TestHeight);
		TestTrue(TEXT("Autokamera im Freien: voller Abstand"), FMath::Abs((Free - FVector(0.f, 0.f, 40.f)).Size() - BFCameraRig::Hypot(TestDistance, TestHeight)) < 1e-3f);
		// Stufenlosigkeit: 1-Grad-Schritte an der Wand (Zentrum 4900) aendern
		// den Abstand nur stetig (bis ca. 40 uu/Grad an der Klemmgrenze,
		// aber nie sprunghaft wie die alten Stufen {1, .75, .55, .35, .18, 0}).
		float MaxStep = 0.f;
		const FVector NearWall(4900.f, 0.f, 40.f);
		for (float A = 0.f; A < 360.f; A += 1.f)
		{
			const FVector P0 = BFCameraRig::ComputeCarCameraPosition(NearWall,
				FVector(FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A)), 0.f), TestDistance, TestHeight);
			const FVector P1 = BFCameraRig::ComputeCarCameraPosition(NearWall,
				FVector(FMath::Cos(FMath::DegreesToRadians(A + 1.f)), FMath::Sin(FMath::DegreesToRadians(A + 1.f)), 0.f), TestDistance, TestHeight);
			MaxStep = FMath::Max(MaxStep, FMath::Abs((P0 - NearWall).Size() - (P1 - NearWall).Size()));
		}
		TestTrue(FString::Printf(TEXT("Autokamera stufenlos (max. Abstandsprung pro Grad %.2f uu)"), MaxStep), MaxStep < 80.f);
	}

	// --- Ecken / Innenraum (P14: 45-Grad-Ebene mit Uebergangsrunden) ---
	TestTrue(TEXT("Ecke (5100, 4000) ausserhalb (45-Grad-Ebene, P14)"), !BFCameraRig::InsideArena(FVector(5100.f, 4000.f, 100.f)));
	TestTrue(TEXT("Innenpunkt (4600, 3300) innerhalb (P14)"), BFCameraRig::InsideArena(FVector(4600.f, 3300.f, 100.f)));
	// 45-Grad-Ecke: (3800,3900) liegt vor der Ebene (Summe 7700 <= 8064, Abstand
	// zur Eckebene 257 uu) und ist innen; (3950,4020) liegt rechnerisch noch
	// innerhalb der Ebene (Summe 7970), aber hinter dem Uebergangsbogen
	// (Radius 900 um (3595,2, 3196): Abstand 897,1 -> nur 2,9 uu) - aussen.
	TestTrue(TEXT("45-Grad-Ecke (3800, 3900) innen (P14)"), BFCameraRig::InsideArena(FVector(3800.f, 3900.f, 100.f)));
	TestTrue(TEXT("Hinter dem Uebergangsbogen (3950, 4020) aussen (P14)"), !BFCameraRig::InsideArena(FVector(3950.f, 4020.f, 100.f)));
	TestTrue(TEXT("Ueber der Decke ausserhalb (FieldHeight)"), !BFCameraRig::InsideArena(FVector(0.f, 0.f, BFConfig::FieldHeight)));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraRigWallCamera, TEXT("Blechfussball.Camera.WallCamera"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraRigWallCamera::RunTest(const FString& Parameters)
{
	const float VerticalHalfDeg = FMath::RadiansToDegrees(BFCameraRig::VerticalHalfFovRad(TestFov, TestAspect));
	const float HalfTol = VerticalHalfDeg + 2.f; // kleine Toleranz ueber dem Halbwinkel
	struct FCase { const char* Name; FVector Car; FVector CarUp; };
	const FCase Cases[] = {
		{ "Wand Y=4079 Z=623.7", FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f), FVector(0.f, -1.f, 0.f) },
		{ "Wand Y=4079 Z=1500", FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 1500.f), FVector(0.f, -1.f, 0.f) },
		{ "Decke (FieldHeight-41)", FVector(0.f, 0.f, BFConfig::FieldHeight - 41.f), FVector(0.f, 0.f, -1.f) },
	};
	const FVector Balls[] = {
		FVector(0.f, 0.f, 93.f), FVector(1500.f, 0.f, 1500.f), FVector(0.f, 3500.f, 93.f)
	};
	for (const auto& Case : Cases)
	{
		for (const FVector& Ball : Balls)
		{
			const auto Result = BFCameraRig::ComputeBallCamera(Case.Car, Ball,
				TestDistance, TestHeight, TestFov, TestAspect, Case.CarUp, true);
			const float Angle = CarAngleDeg(Result, Case.Car);
			const bool bBehind = FVector::DotProduct(Case.Car - Result.Position, Result.LookDir) <= 0.f;
			AddInfo(FString::Printf(TEXT("Ball=(%.0f,%.0f,%.0f): Abstand=%.1f Winkel=%.1f (Halbwinkel %.2f) hinter=%d"),
				Ball.X, Ball.Y, Ball.Z, Result.Length, Angle, VerticalHalfDeg, bBehind ? 1 : 0));
			const FString Label = FString(Case.Name);
			// P15b: an der Wand darf die Kamera durch die Wand nach draussen.
			TestTrue(Label + TEXT(": Position im Ballkamera-Volumen"), BFCameraRig::InsideBallCamVolume(Result.Position, Result.Focus));
			TestTrue(Label + TEXT(": Abstand >= 200"), Result.Length >= 199.9f);
			TestTrue(Label + TEXT(": Auto im Bild (Winkel <= Halbwinkel+Toleranz)"), Angle <= HalfTol);
			TestTrue(Label + TEXT(": Auto sichtbar (TryProjectLook)"), IsVisibleLook(Result, Case.Car, 1.02f));
			TestTrue(Label + TEXT(": Auto nicht hinter der Kamera"), !bBehind);
			// Invariante der vektorellen Klemmung: Winkel Blick->Auto <= K.
			const FVector ToCar = (Case.Car - Result.Position).GetSafeNormal();
			TestTrue(Label + TEXT(": Blick geklemmt (Winkel zum Auto <= K)"),
				FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Result.LookDir, ToCar), -1.f, 1.f))) <= Result.PitchClampDeg + 0.02f);
		}
	}

	// --- Weiche Hochachse ---
	TestTrue(TEXT("EffectiveUp: flach == Welt-Hochachse"), BFCameraRig::EffectiveUp(FVector::UpVector, true).Equals(FVector::UpVector, 1e-5f));
	TestTrue(TEXT("EffectiveUp: Wand im Bodenkontakt == Fahrzeug-Up"), BFCameraRig::EffectiveUp(FVector(0.f, -1.f, 0.f), true).Equals(FVector(0.f, -1.f, 0.f), 1e-5f));
	TestTrue(TEXT("EffectiveUp: Decke im Bodenkontakt == Fahrzeug-Up"), BFCameraRig::EffectiveUp(FVector(0.f, 0.f, -1.f), true).Equals(FVector(0.f, 0.f, -1.f), 1e-5f));
	TestTrue(TEXT("EffectiveUp: in der Luft Welt-Hochachse (kein Mitkippen)"), BFCameraRig::EffectiveUp(FVector(0.f, -1.f, 0.f), false).Equals(FVector::UpVector, 1e-5f));

	// --- Autokamera an Wand und Decke: kein Abstand 0, Position innen ---
	{
		const FVector WallPos = BFCameraRig::ComputeCarCameraPosition(FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f),
			FVector(1.f, 0.f, 0.f), TestDistance, TestHeight, FVector(0.f, -1.f, 0.f), true);
		TestTrue(TEXT("Autokamera Wand: Position in der Arena"), BFCameraRig::InsideArena(WallPos));
		TestTrue(TEXT("Autokamera Wand: Abstand > 1 (kein Abstand 0)"), (WallPos - FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f)).Size() > 1.f);
		// Abstand vom geklemmten Zentrum (Auto liegt 3 uu ueber dem Rand M).
		TestTrue(TEXT("Autokamera Wand: Abstand <= hypot(D,H)"), (WallPos - BFCameraRig::ClampToInterior(FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f))).Size() <= BFCameraRig::Hypot(TestDistance, TestHeight) + 1e-3f);
		const FVector WallParallel = BFCameraRig::ComputeCarCameraPosition(FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f),
			FVector(0.f, -1.f, 0.f), TestDistance, TestHeight, FVector(0.f, -1.f, 0.f), true);
		TestTrue(TEXT("Autokamera Wand (Fahrt parallel zu U): Position in der Arena"), BFCameraRig::InsideArena(WallParallel));
		TestTrue(TEXT("Autokamera Wand (Fahrt parallel zu U): Abstand > 1"), (WallParallel - FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f)).Size() > 1.f);
		const auto Ceiling = BFCameraRig::ComputeCarCamera(FVector(0.f, 0.f, BFConfig::FieldHeight - 41.f),
			FVector(1.f, 0.f, 0.f), TestDistance, TestHeight, FVector(0.f, 0.f, -1.f), true);
		TestTrue(TEXT("Autokamera Decke: Position in der Arena"), BFCameraRig::InsideArena(Ceiling.Position));
		TestTrue(TEXT("Autokamera Decke: Abstand > 1"), Ceiling.Length > 1.f);
		TestTrue(TEXT("Autokamera Decke: Blickziel entlang U unter dem Auto"), Ceiling.LookTarget.Z < BFConfig::FieldHeight - 41.f);
	}

	// --- Verlauf entlang der Wand: keine Sprünge, alle Positionen innen ---
	TestTrue(TEXT("Wand-Verlauf Ball Mitte: Gierrate <= 400 deg/s, Schritte <= 60 uu, innen"),
		CheckWallTrajectory(FVector(0.f, 0.f, 93.f), FVector(0.f, -1.f, 0.f), 60.f));
	TestTrue(TEXT("Wand-Verlauf Ball hoch: Gierrate <= 400 deg/s, Schritte <= 60 uu, innen"),
		CheckWallTrajectory(FVector(1500.f, 0.f, 1500.f), FVector(0.f, -1.f, 0.f), 60.f));

	// --- Fokus ausserhalb (Auto ueber der Decke): geklemmt, innen, Abstand > 0 ---
	{
		const auto Result = BFCameraRig::ComputeBallCamera(FVector(0.f, 0.f, 2100.f), FVector(0.f, 0.f, 93.f),
			TestDistance, TestHeight, TestFov, TestAspect, FVector(0.f, 0.f, -1.f), true);
		TestTrue(TEXT("Fokus ausserhalb: Position in der Arena"), BFCameraRig::InsideArena(Result.Position));
		TestTrue(TEXT("Fokus ausserhalb: Abstand > 0"), Result.Length > 1.f);
		TestTrue(TEXT("Fokus ausserhalb: Fokus in der Arena"), BFCameraRig::InsideArena(Result.Focus));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraRigGoalCamera, TEXT("Blechfussball.Camera.GoalCamera"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraRigGoalCamera::RunTest(const FString& Parameters)
{
	const float VerticalHalfDeg = FMath::RadiansToDegrees(BFCameraRig::VerticalHalfFovRad(TestFov, TestAspect));
	const float HalfTol = VerticalHalfDeg + 2.f;
	const float FL = BFConfig::FieldHalfLength, GW = BFConfig::GoalHalfWidth, GD = BFConfig::GoalDepth, GH = BFConfig::GoalHeight;

	// --- Torraum zaehlt zum erlaubten Kamerabereich, Grenzen bleiben ---
	TestTrue(TEXT("Torraum innen (X=FL+300)"), BFCameraRig::InsideArena(FVector(FL + 300.f, 0.f, 100.f)));
	TestTrue(TEXT("Torraum negativ (X=-(FL+300))"), BFCameraRig::InsideArena(FVector(-(FL + 300.f), 0.f, 100.f)));
	TestTrue(TEXT("Hinter der Torrueckwand aussen"), !BFCameraRig::InsideArena(FVector(FL + GD, 0.f, 100.f)));
	TestTrue(TEXT("Neben der Toroeffnung aussen"), !BFCameraRig::InsideArena(FVector(FL + 100.f, GW + 100.f, 100.f)));
	TestTrue(TEXT("Ueber dem Tor aussen"), !BFCameraRig::InsideArena(FVector(FL + 100.f, 0.f, GH + 100.f)));
	TestTrue(TEXT("Torraum Rand: 20 uu vor der Rueckwand innen"), BFCameraRig::InsideArena(FVector(FL + GD - 20.f, 0.f, 100.f)));
	TestTrue(TEXT("Torraum Rand: 20 uu unter dem Querbalken innen"), BFCameraRig::InsideArena(FVector(FL + 100.f, 0.f, GH - 20.f)));
	TestTrue(TEXT("ClampToInterior: Auto im Tor bleibt im Tor"),
		BFCameraRig::ClampToInterior(FVector(FL + 500.f, 100.f, 60.f)).Equals(FVector(FL + 500.f, 100.f, 60.f), 1e-3f));

	// --- Auto im Tor, Ball auf dem Feld / hoch / im Tor ---
	const float GoalXOffsets[] = { 50.f, 100.f, 250.f, 400.f, 600.f, 800.f };
	const float GoalYs[] = { 0.f, 300.f, -300.f, 600.f, -800.f }; // P13: Originalwerte, innerhalb +-GoalHalfWidth (892.755)
	const float GoalZs[] = { 40.7f, 250.f, 500.f };
	int32 Cases = 0;
	float MinLength = FLT_MAX;
	float MaxCarAngle = 0.f;
	FString FirstBad;
	for (const float Side : { 1.f, -1.f })
	{
		for (const float OffX : GoalXOffsets)
		{
			for (const float Y : GoalYs)
			{
				for (const float Z : GoalZs)
				{
					const FVector Car(Side * (FL + OffX), Y, Z);
					const FVector Balls[] = {
						FVector(0.f, 0.f, 93.f),
						FVector(Side * (FL - 1200.f), 0.f, 93.f),
						FVector(0.f, 0.f, 1500.f),
						FVector(Side * (FL + 200.f), 0.f, 93.f),
					};
					for (const FVector& Ball : Balls)
					{
						const auto Result = BFCameraRig::ComputeBallCamera(Car, Ball,
							TestDistance, TestHeight, TestFov, TestAspect, FVector::UpVector, true);
						const float Angle = CarAngleDeg(Result, Car);
						const bool bBehind = FVector::DotProduct(Car - Result.Position, Result.LookDir) <= 0.f;
						++Cases;
						MinLength = FMath::Min(MinLength, Result.Length);
						MaxCarAngle = FMath::Max(MaxCarAngle, Angle);
						const bool bOk = BFCameraRig::InsideArena(Result.Position) && Result.Length >= 199.9f
							&& Angle <= HalfTol && !bBehind && IsVisibleLook(Result, Car, 1.02f);
						if (!bOk && FirstBad.IsEmpty())
						{
							FirstBad = FString::Printf(TEXT("Auto=(%.0f,%.0f,%.0f) Ball=(%.0f,%.0f,%.0f): Pos=(%.0f,%.0f,%.0f) innen=%d Abstand=%.1f Winkel=%.1f hinter=%d"),
								Car.X, Car.Y, Car.Z, Ball.X, Ball.Y, Ball.Z, Result.Position.X, Result.Position.Y, Result.Position.Z,
								BFCameraRig::InsideArena(Result.Position) ? 1 : 0, Result.Length, Angle, bBehind ? 1 : 0);
						}
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Torfaelle: %d, kleinster Abstand %.1f, groesster Auto-Winkel %.1f (Halbwinkel %.2f)"), Cases, MinLength, MaxCarAngle, VerticalHalfDeg));
	TestEqual(TEXT("Torfaelle Anzahl (2 Seiten x 6 X x 5 Y x 3 Z x 4 Baelle)"), Cases, 720);
	TestTrue(TEXT("Alle Torfaelle: Position in der Arena, Abstand >= 200, Auto sichtbar, nicht hinter der Kamera") + (FirstBad.IsEmpty() ? FString() : TEXT(" - erster Fehler: ") + FirstBad),
		FirstBad.IsEmpty());

	// --- Autokamera im Tor: kein Abstand 0, Position in der Arena ---
	for (const float Side : { 1.f, -1.f })
	{
		for (const float OffX : { 80.f, 400.f, 800.f })
		{
			for (const float DirX : { -1.f, 1.f })
			{
				const FVector Car(Side * (FL + OffX), 0.f, 40.7f);
				const auto Result = BFCameraRig::ComputeCarCamera(Car, FVector(DirX, 0.f, 0.f),
					TestDistance, TestHeight, FVector::UpVector, true);
				TestTrue(FString::Printf(TEXT("Autokamera Tor X=%.0f DirX=%.0f: Position in der Arena"), Car.X, DirX),
					BFCameraRig::InsideArena(Result.Position));
				TestTrue(FString::Printf(TEXT("Autokamera Tor X=%.0f DirX=%.0f: Abstand > 1"), Car.X, DirX), Result.Length > 1.f);
			}
		}
	}

	// --- Zufahrt ins Tor (60 FPS, Glaettung): Position bleibt innen, Auto sichtbar ---
	{
		const float Dt = 1.f / 60.f;
		BFCameraRig::FBallCameraSmoothed State;
		bool bOk = true, bFirst = true;
		FString FirstBadApproach;
		for (float X = 4800.f; X <= 5890.f + 1e-3f; X += 1000.f * Dt) // P13: 320 vor Torlinie bis 110 vor Rueckwand
		{
			const FVector Car(X, 0.f, 40.7f);
			const FVector Ball(0.f, 0.f, 93.f);
			const auto Desired = BFCameraRig::ComputeBallCamera(Car, Ball,
				TestDistance, TestHeight, TestFov, TestAspect, FVector::UpVector, true);
			BFCameraRig::SmoothBallCamera(State, Desired, Dt, Desired.HorizontalDist < 150.f);
			const FVector Position = BFCameraRig::SmoothedCameraPosition(Desired.Focus, State);
			const FVector Look = BFCameraRig::ComputeClampedLookDirection(Position, Car, Ball,
				TestFov, TestAspect);
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
				FVector::DotProduct(Look, (Car - Position).GetSafeNormal()), -1.f, 1.f)));
			const bool bBehind = FVector::DotProduct(Car - Position, Look) <= 0.f;
			FVector2D UV;
			const bool bVisible = BFCameraRig::TryProjectLook(Position, Look, FVector::UpVector,
				TestFov, TestAspect, Car, UV) && FMath::Abs(UV.X) <= 1.02f && FMath::Abs(UV.Y) <= 1.02f;
			if (!BFCameraRig::InsideArena(Position) || Angle > HalfTol || bBehind || !bVisible)
			{
				bOk = false;
				if (FirstBadApproach.IsEmpty())
					FirstBadApproach = FString::Printf(TEXT("X=%.0f Pos=(%.0f,%.0f,%.0f) innen=%d Winkel=%.1f hinter=%d sichtbar=%d"),
						X, Position.X, Position.Y, Position.Z, BFCameraRig::InsideArena(Position) ? 1 : 0, Angle, bBehind ? 1 : 0, bVisible ? 1 : 0);
			}
			bFirst = false;
		}
		TestTrue(TEXT("Zufahrt ins Tor (60 FPS): Position innen, Auto sichtbar") + (FirstBadApproach.IsEmpty() ? FString() : TEXT(" - erster Fehler: ") + FirstBadApproach), bOk);
		(void)bFirst;
	}

	// --- Puffer: Feldpunkte verhalten sich unveraendert (Stichprobe) ---
	TestTrue(TEXT("Feldpunkt (0,0,40.7) weiterhin innen"), BFCameraRig::InsideArena(FVector(0.f, 0.f, 40.7f)));
	TestTrue(TEXT("Feldpunkt (4600,3300,100) weiterhin innen (P14)"), BFCameraRig::InsideArena(FVector(4600.f, 3300.f, 100.f)));

	return true;
}

// P12: rl_nah-Kamera (270/110/110 aus GetBFPhysicsProfileData()) - gleiches
// Raster wie Camera.BallCamFraming, dazu Wand- und Torfaelle wie
// WallCamera/GoalCamera, aber mit der RL-Kamera.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraRigRLCameraFraming, TEXT("Blechfussball.Camera.RLCameraFraming"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraRigRLCameraFraming::RunTest(const FString& Parameters)
{
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	const FBFPhysicsProfileData& PD = GetBFPhysicsProfileData();
	const float RLDist = PD.CameraDistance, RLHeight = PD.CameraHeight, RLFov = PD.CameraFov;
	const float Aspect = 16.f / 9.f;
	auto IsVisibleRL = [RLFov, Aspect](const BFCameraRig::FBallCameraResult& Result, const FVector& Target, float Tol)
	{
		FVector2D UV;
		if (!BFCameraRig::TryProject(Result.Position, Result.YawDeg, Result.PitchDeg, RLFov, Aspect, Target, UV)) return false;
		return FMath::Abs(UV.X) <= Tol && FMath::Abs(UV.Y) <= Tol;
	};

	// --- Raster exakt wie BallCamFraming ---
	int64 Total = 0, CarVisible = 0, BothVisible = 0;
	float MinLength = FLT_MAX;
	for (float X = -5000.f; X <= 5000.f; X += 500.f)
		for (float Y = -3950.f; Y <= 3950.f; Y += 494.f)
			for (const float Cz : { 40.7f, 400.f, 1000.f, 1700.f })
				for (float Bx = -5000.f; Bx <= 5000.f; Bx += 1000.f)
					for (float By = -3900.f; By <= 3900.f; By += 975.f)
						for (const float Bz : { 93.f, 400.f, 900.f, 1500.f, 1900.f })
						{
							const FVector Car(X, Y, Cz);
							const FVector Ball(Bx, By, Bz);
							if (!BFCameraRig::InsideArena(Car, 30.f * BFConfig::ArenaHorizontalScale) || !BFCameraRig::InsideArena(Ball, 60.f * BFConfig::ArenaHorizontalScale)) continue;
							if (BFCameraRig::Hypot(X - Bx, Y - By) < 150.f) continue;
							const auto Result = BFCameraRig::ComputeBallCamera(Car, Ball, RLDist, RLHeight, RLFov, Aspect);
							++Total;
							MinLength = FMath::Min(MinLength, Result.Length);
							const bool bCar = IsVisibleRL(Result, Car, 0.95f);
							const bool bBall = IsVisibleRL(Result, Ball, 1.0f);
							if (bCar) ++CarVisible;
							if (bCar && bBall) ++BothVisible;
						}
	// P14: wie BallCamFraming, 588040 gueltige Stellungen (P13: 621480).
	TestTrue(FString::Printf(TEXT("RL-Raster deckt die Referenz ab (588040 Stellungen P14, erhalten %lld)"), Total), Total == (int64)588040);
	const float CarPct = Total > 0 ? 100.f * CarVisible / (float)Total : 0.f;
	const float BothPct = Total > 0 ? 100.f * BothVisible / (float)Total : 0.f;
	AddInfo(FString::Printf(TEXT("RL-Raster: Stellungen %lld, Auto %.2f %% (%lld), beide %.2f %% (%lld), kleinster Abstand %.2f"), Total, CarPct, CarVisible, BothPct, BothVisible, MinLength));
	TestTrue(FString::Printf(TEXT("RL: Auto im Bild >= 99 %% (%.2f %%, %lld/%lld)"), CarPct, CarVisible, Total), CarPct >= 99.f);
	TestTrue(FString::Printf(TEXT("RL: Auto und Ball im Bild >= 90 %% (%.2f %%, %lld/%lld)"), BothPct, BothVisible, Total), BothPct >= 90.f);
	TestTrue(FString::Printf(TEXT("RL: Abstand nie < 200 (Minimum %.2f)"), MinLength), MinLength >= 199.9f);

	// --- Wandfaelle wie WallCamera, mit RL-Kamera ---
	{
		const float VerticalHalfDeg = FMath::RadiansToDegrees(BFCameraRig::VerticalHalfFovRad(RLFov, Aspect));
		struct FCase { const char* Name; FVector Car; FVector CarUp; };
		const FCase Cases[] = {
			{ "Wand Y=4079 Z=623.7", FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f), FVector(0.f, -1.f, 0.f) },
			{ "Wand Y=4079 Z=1500", FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 1500.f), FVector(0.f, -1.f, 0.f) },
			{ "Decke (FieldHeight-41)", FVector(0.f, 0.f, BFConfig::FieldHeight - 41.f), FVector(0.f, 0.f, -1.f) },
		};
		const FVector Balls[] = {
			FVector(0.f, 0.f, 93.f), FVector(1500.f, 0.f, 1500.f), FVector(0.f, 3500.f, 93.f)
		};
		for (const auto& Case : Cases)
		{
			for (const FVector& Ball : Balls)
			{
				const auto Result = BFCameraRig::ComputeBallCamera(Case.Car, Ball, RLDist, RLHeight, RLFov, Aspect, Case.CarUp, true);
				AddInfo(FString::Printf(TEXT("RL %s Ball=(%.0f,%.0f,%.0f): Abstand=%.1f Pos-Abstand zum Auto=%.1f innen=%d"), *FString(Case.Name), Ball.X, Ball.Y, Ball.Z, Result.Length, (Result.Position - Case.Car).Size(), BFCameraRig::InsideArena(Result.Position) ? 1 : 0));
				const FString Label = FString(Case.Name);
				TestTrue(Label + TEXT(": RL Position im Ballkamera-Volumen"), BFCameraRig::InsideBallCamVolume(Result.Position, Result.Focus));
				TestTrue(Label + TEXT(": RL Kamera nicht im Auto (Abstand > 80)"), (Result.Position - Case.Car).Size() > 80.f);
				TestTrue(Label + TEXT(": RL Abstand >= 200"), Result.Length >= 199.9f);
				(void)VerticalHalfDeg;
			}
		}
	}

	// --- Torfaelle wie GoalCamera, mit RL-Kamera ---
	{
		const float FL = BFConfig::FieldHalfLength;
		const float GoalXOffsets[] = { 50.f, 100.f, 250.f, 400.f, 600.f, 800.f };
		const float GoalYs[] = { 0.f, 300.f, -300.f, 600.f, -800.f };
		const float GoalZs[] = { 40.7f, 250.f, 500.f };
		int32 Cases = 0;
		float MinLengthGoal = FLT_MAX;
		FString FirstBad;
		for (const float Side : { 1.f, -1.f })
		{
			for (const float OffX : GoalXOffsets)
			{
				for (const float Y : GoalYs)
				{
					for (const float Z : GoalZs)
					{
						const FVector Car(Side * (FL + OffX), Y, Z);
						const FVector Balls[] = {
							FVector(0.f, 0.f, 93.f),
							FVector(Side * (FL - 1200.f), 0.f, 93.f),
							FVector(0.f, 0.f, 1500.f),
							FVector(Side * (FL + 200.f), 0.f, 93.f),
						};
						for (const FVector& Ball : Balls)
						{
							const auto Result = BFCameraRig::ComputeBallCamera(Car, Ball, RLDist, RLHeight, RLFov, Aspect, FVector::UpVector, true);
							++Cases;
							MinLengthGoal = FMath::Min(MinLengthGoal, Result.Length);
							const bool bOk = BFCameraRig::InsideArena(Result.Position) && Result.Length >= 199.9f && (Result.Position - Car).Size() > 80.f;
							if (!bOk && FirstBad.IsEmpty())
							{
								FirstBad = FString::Printf(TEXT("Auto=(%.0f,%.0f,%.0f) Ball=(%.0f,%.0f,%.0f): Pos=(%.0f,%.0f,%.0f) innen=%d Abstand=%.1f Pos-Abstand=%.1f"),
									Car.X, Car.Y, Car.Z, Ball.X, Ball.Y, Ball.Z, Result.Position.X, Result.Position.Y, Result.Position.Z,
									BFCameraRig::InsideArena(Result.Position) ? 1 : 0, Result.Length, (Result.Position - Car).Size());
							}
						}
					}
				}
			}
		}
		AddInfo(FString::Printf(TEXT("RL Torfaelle: %d, kleinster Abstand %.1f"), Cases, MinLengthGoal));
		TestEqual(TEXT("RL Torfaelle Anzahl (2 Seiten x 6 X x 5 Y x 3 Z x 4 Baelle)"), Cases, 720);
		TestTrue(TEXT("RL Torfaelle: Position in der Arena, Abstand >= 200, Kamera nicht im Auto") + (FirstBad.IsEmpty() ? FString() : TEXT(" - erster Fehler: ") + FirstBad), FirstBad.IsEmpty());
	}

	// --- P15b: Ballkamera an der Wand wie im Referenzvideo ---
	// Voller Abstand, Kamera in Gegenrichtung zum Ball (Ball in der Arena:
	// also draussen), Horizont aufrecht - gleich, ob das Auto an der Wand
	// haftet oder gerade abspringt.
	{
		const float Full = BFCameraRig::Hypot(RLDist, RLHeight);
		struct FWall { const TCHAR* Name; FVector Car; FVector In; };
		const float CX = BFConfig::FieldHalfLength - BFConfig::CornerCut * 0.5f - 12.f;
		const float CY = BFConfig::FieldHalfWidth - BFConfig::CornerCut * 0.5f - 12.f;
		const FWall Walls[] = {
			{ TEXT("Seitenwand"), FVector(0.f, BFConfig::FieldHalfWidth - 17.f, 700.f), FVector(0.f, -1.f, 0.f) },
			{ TEXT("Stirnwand"), FVector(-(BFConfig::FieldHalfLength - 17.f), 1700.f, 900.f), FVector(1.f, 0.f, 0.f) },
			{ TEXT("Ecke"), FVector(CX, -CY, 1200.f), FVector(-0.70710678f, 0.70710678f, 0.f) },
		};
		for (const FWall& W : Walls)
		{
			const FVector Ball = W.Car + W.In * 1500.f;
			const auto OnWall = BFCameraRig::ComputeBallCamera(W.Car, Ball, RLDist, RLHeight, RLFov, Aspect, W.In, true);
			const auto InAir = BFCameraRig::ComputeBallCamera(W.Car, Ball, RLDist, RLHeight, RLFov, Aspect, W.In, false);
			const FString L(W.Name);
			TestTrue(L + FString::Printf(TEXT(": voller Abstand (%.1f von %.1f)"), OnWall.Length, Full), FMath::Abs(OnWall.Length - Full) < 0.5f);
			TestTrue(L + TEXT(": Kamera steht draussen"), !BFCameraRig::InsideArena(OnWall.Position, 0.f));
			TestTrue(L + TEXT(": Horizont aufrecht"), OnWall.Up.Equals(FVector::UpVector, 1e-5f));
			TestTrue(L + TEXT(": Abspringen ohne Kamerasprung"),
				(OnWall.Position - InAir.Position).Size() < 1e-3f && (OnWall.LookDir - InAir.LookDir).Size() < 1e-4f);
		}
		// Auch beim groessten Reglerabstand vor den Tribuenen bleiben.
		const auto Wide = BFCameraRig::ComputeBallCamera(Walls[0].Car, FVector(0.f, 0.f, 700.f), 1000.f, 110.f, RLFov, Aspect, Walls[0].In, true);
		TestTrue(TEXT("Abstand 1000: Kamera hoechstens 420 uu hinter der Wand"),
			Wide.Position.Y <= BFConfig::FieldHalfWidth + BFCameraRig::BallCamOutside + 0.5f);

		// Autokamera: Fahrt entlang der Wand gerade, schraeg, hoch und runter.
		{
			const FVector Wall(0.f, BFConfig::FieldHalfWidth - 17.f, 1000.f), WU(0.f, -1.f, 0.f), Heading(0.f, 1.f, 0.f);
			for (float A = 0.f; A < 360.f; A += 15.f)
			{
				const float Rad = FMath::DegreesToRadians(A);
				const FVector CarFwd(FMath::Cos(Rad), 0.f, FMath::Sin(Rad));
				const FVector CF = BFCameraRig::CarCameraForward(CarFwd, Heading, WU);
				const auto C = BFCameraRig::ComputeCarCamera(Wall, CF, RLDist, RLHeight, WU, true);
				const FVector ViewUp = BFCameraRig::CarCameraViewUp(C.ForwardPlane, WU);
				const FString L = FString::Printf(TEXT("Autokamera Wand %.0f Grad"), A);
				TestTrue(L + TEXT(": Kamera hinter dem Auto"), FVector::DotProduct((Wall - C.Position).GetSafeNormal(), CarFwd) > 0.85f);
				TestTrue(L + TEXT(": in der Arena"), BFCameraRig::InsideArena(C.Position));
				TestTrue(L + TEXT(": Bild-oben eindeutig"), FMath::Abs(FVector::DotProduct(ViewUp, (C.LookTarget - C.Position).GetSafeNormal())) < 0.9f);
				if (FMath::Abs(CarFwd.Z) < 0.7f) TestTrue(L + TEXT(": Horizont aufrecht"), ViewUp.Equals(FVector::UpVector, 1e-5f));
			}
			// Ebene Fahrbahn: exakt wie bisher.
			TestTrue(TEXT("Autokamera eben: Fahrtrichtung unveraendert"), BFCameraRig::CarCameraForward(FVector(0.f, 0.8f, 0.6f), Heading, FVector::UpVector).Equals(Heading, 0.f));
			TestTrue(TEXT("Autokamera eben: Bild-oben unveraendert"), BFCameraRig::CarCameraViewUp(Heading, FVector::UpVector).Equals(FVector::UpVector, 0.f));
			// Absprung von Wand und Decke: Hochachse dreht stufenlos nach oben.
			for (const FVector& Start : { WU, FVector(0.f, 0.f, -1.f) })
			{
				FVector U = Start;
				float MaxDeg = 0.f;
				for (int32 i = 0; i < 90; ++i)
				{
					const FVector N = BFCameraRig::SmoothUp(U, FVector::UpVector, 1.f - FMath::Exp(-8.f / 60.f), FVector(1.f, 0.f, 0.f));
					MaxDeg = FMath::Max(MaxDeg, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector::DotProduct(U, N), -1.f, 1.f))));
					U = N;
				}
				TestTrue(FString::Printf(TEXT("Absprung: Hochachse stufenlos (max. %.1f Grad je Bild)"), MaxDeg), MaxDeg < 45.f);
				TestTrue(TEXT("Absprung: Hochachse nach 1,5 s wieder Welt-oben"), U.Equals(FVector::UpVector, 1e-3f));
			}
		}

		// Hochfahren vom Boden an die Wand, Ball laeuft vor dem Auto mit.
		BFCameraRig::FBallCameraSmoothed State;
		FVector Prev = FVector::ZeroVector;
		float MaxStep = 0.f;
		const float Dt = 1.f / 60.f, Speed = 1400.f, WallY = BFConfig::FieldHalfWidth - 17.f;
		bool bFirst = true, bVolume = true;
		for (float S = 0.f; S < 2600.f; S += Speed * Dt)
		{
			const float Climb = FMath::Max(0.f, S - 1000.f);
			const FVector Car(S * 0.3f, FMath::Min(WallY - 1000.f + S, WallY), 31.f + Climb);
			const FVector Ball(Car.X + 250.f, Car.Y - 80.f, Car.Z + 150.f);
			const auto D = BFCameraRig::ComputeBallCamera(Car, Ball, RLDist, RLHeight, RLFov, Aspect,
				Climb > 0.f ? FVector(0.f, -1.f, 0.f) : FVector::UpVector, true);
			BFCameraRig::SmoothBallCamera(State, D, Dt, D.HorizontalDist < 150.f);
			const FVector P = BFCameraRig::SmoothedCameraPosition(D.Focus, State);
			bVolume &= BFCameraRig::InsideBallCamVolume(P, D.Focus);
			if (!bFirst) MaxStep = FMath::Max(MaxStep, (float)(P - Prev).Size());
			bFirst = false;
			Prev = P;
		}
		AddInfo(FString::Printf(TEXT("P15b Hochfahren: groesster Kameraschritt %.1f uu je Bild (Auto %.1f)"), MaxStep, Speed * Dt));
		TestTrue(TEXT("Hochfahren: Kamera im erlaubten Volumen"), bVolume);
		TestTrue(FString::Printf(TEXT("Hochfahren: keine Spruenge (%.1f uu)"), MaxStep), MaxStep < 2.f * Speed * Dt);
	}

	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	return true;
}

// P12-Nachtrag Kamerawinkel: CameraAngle (Grad; + = steiler nach unten,
// - = flacher) neigt den Blick von Auto- und Ballkamera, die Kameraposition
// bleibt unveraendert, das Auto bleibt bei +-15 Grad sichtbar. 0 = exakt
// bisheriges Verhalten.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraRigAngleSetting, TEXT("Blechfussball.Camera.AngleSetting"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraRigAngleSetting::RunTest(const FString& Parameters)
{
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	const FBFPhysicsProfileData& PD = GetBFPhysicsProfileData();
	const float D = PD.CameraDistance, H = PD.CameraHeight, Fov = PD.CameraFov;
	const float Aspect = 16.f / 9.f;
	auto PitchOf = [](const FVector& Dir) { return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Dir.Z, -1.f, 1.f))); };

	// --- Autokamera ---
	const FVector Center(0.f, 0.f, 28.5f);
	const FVector Fwd(1.f, 0.f, 0.f);
	const auto Car0 = BFCameraRig::ComputeCarCamera(Center, Fwd, D, H, FVector::UpVector, true);
	const auto CarPos = BFCameraRig::ComputeCarCamera(Center, Fwd, D, H, FVector::UpVector, true, 10.f);
	const auto CarNeg = BFCameraRig::ComputeCarCamera(Center, Fwd, D, H, FVector::UpVector, true, -10.f);
	const FVector Dir0 = (Car0.LookTarget - Car0.Position).GetSafeNormal();
	const FVector DirP = (CarPos.LookTarget - CarPos.Position).GetSafeNormal();
	const FVector DirN = (CarNeg.LookTarget - CarNeg.Position).GetSafeNormal();
	TestTrue(TEXT("Autokamera: Winkel 0 unveraendert (LookTarget = Center+Fwd*150+Up*40)"),
		(Car0.LookTarget - (Center + Fwd * 150.f + FVector(0.f, 0.f, 40.f))).Size() < 1e-3f);
	TestTrue(FString::Printf(TEXT("Autokamera: +10 Grad blickt ~10 Grad steiler nach unten (%.2f)"), PitchOf(Dir0) - PitchOf(DirP)),
		FMath::Abs((PitchOf(Dir0) - PitchOf(DirP)) - 10.f) < 0.1f);
	TestTrue(FString::Printf(TEXT("Autokamera: -10 Grad blickt ~10 Grad flacher (%.2f)"), PitchOf(DirN) - PitchOf(Dir0)),
		FMath::Abs((PitchOf(DirN) - PitchOf(Dir0)) - 10.f) < 0.1f);
	TestTrue(TEXT("Autokamera: Position bleibt beim Winkel"),
		(CarPos.Position - Car0.Position).Size() < 1e-4f && (CarNeg.Position - Car0.Position).Size() < 1e-4f);
	auto ProjectCarY = [&](const BFCameraRig::FCarCameraResult& R)
	{
		FVector2D UV;
		const FVector Look = (R.LookTarget - R.Position).GetSafeNormal();
		if (!BFCameraRig::TryProjectLook(R.Position, Look, FVector::UpVector, Fov, Aspect, Center, UV)) return -99.f;
		return (float)UV.Y;
	};
	const float Y0 = ProjectCarY(Car0), YPos = ProjectCarY(CarPos), YNeg = ProjectCarY(CarNeg);
	TestTrue(FString::Printf(TEXT("Autokamera: +10 hebt das Auto im Bild (UV %.3f -> %.3f)"), Y0, YPos), YPos > Y0 + 0.05f);
	TestTrue(FString::Printf(TEXT("Autokamera: -10 senkt das Auto im Bild (UV %.3f -> %.3f)"), Y0, YNeg), YNeg < Y0 - 0.05f);

	for (float Angle : { -15.f, -10.f, 0.f, 10.f, 15.f })
	{
		const auto R = BFCameraRig::ComputeCarCamera(Center, Fwd, D, H, FVector::UpVector, true, Angle);
		FVector2D UV;
		const FVector Look = (R.LookTarget - R.Position).GetSafeNormal();
		const bool bOk = BFCameraRig::TryProjectLook(R.Position, Look, FVector::UpVector, Fov, Aspect, Center, UV);
		TestTrue(FString::Printf(TEXT("Autokamera %.0f Grad: Auto sichtbar (UV %.2f/%.2f)"), Angle, UV.X, UV.Y),
			bOk && FMath::Abs(UV.X) <= 1.f && FMath::Abs(UV.Y) <= 1.f);
	}

	// --- Ballkamera ---
	const FVector Ball(1500.f, 0.f, 400.f);
	const auto B0 = BFCameraRig::ComputeBallCamera(Center, Ball, D, H, Fov, Aspect);
	const auto BP = BFCameraRig::ComputeBallCamera(Center, Ball, D, H, Fov, Aspect, FVector::UpVector, true, 10.f);
	const auto BN = BFCameraRig::ComputeBallCamera(Center, Ball, D, H, Fov, Aspect, FVector::UpVector, true, -10.f);
	TestTrue(TEXT("Ballkamera: Position bleibt beim Winkel"),
		(BP.Position - B0.Position).Size() < 1e-3f && (BN.Position - B0.Position).Size() < 1e-3f);
	TestTrue(FString::Printf(TEXT("Ballkamera: +10 blickt steiler nach unten (%.2f -> %.2f)"), PitchOf(B0.LookDir), PitchOf(BP.LookDir)),
		PitchOf(BP.LookDir) < PitchOf(B0.LookDir) - 3.f);
	TestTrue(FString::Printf(TEXT("Ballkamera: -10 blickt flacher (%.2f -> %.2f)"), PitchOf(B0.LookDir), PitchOf(BN.LookDir)),
		PitchOf(BN.LookDir) > PitchOf(B0.LookDir) + 3.f);

	for (float Angle : { -15.f, -10.f, 0.f, 10.f, 15.f })
	{
		const auto R = BFCameraRig::ComputeBallCamera(Center, Ball, D, H, Fov, Aspect, FVector::UpVector, true, Angle);
		FVector2D UV;
		const bool bOk = BFCameraRig::TryProjectLook(R.Position, R.LookDir, FVector::UpVector, Fov, Aspect, Center, UV);
		TestTrue(FString::Printf(TEXT("Ballkamera %.0f Grad: Auto sichtbar (UV %.2f/%.2f)"), Angle, UV.X, UV.Y),
			bOk && FMath::Abs(UV.X) <= 1.02f && FMath::Abs(UV.Y) <= 1.02f);
	}

	// --- Wandfall: Kameraposition und Abstand bleiben beim Winkel unveraendert ---
	{
		const FVector WallCar(0.f, BFConfig::FieldHalfWidth - 17.f, 623.7f);
		const FVector WallUp(0.f, -1.f, 0.f);
		const FVector WallBall(0.f, 0.f, 93.f);
		const auto W0 = BFCameraRig::ComputeBallCamera(WallCar, WallBall, D, H, Fov, Aspect, WallUp, true);
		const auto WP = BFCameraRig::ComputeBallCamera(WallCar, WallBall, D, H, Fov, Aspect, WallUp, true, 10.f);
		TestTrue(TEXT("Ballkamera Wand: Position unabhaengig vom Winkel"), (WP.Position - W0.Position).Size() < 1e-3f);
		TestTrue(TEXT("Ballkamera Wand: Position im Ballkamera-Volumen"), BFCameraRig::InsideBallCamVolume(WP.Position, WP.Focus));
		TestTrue(TEXT("Ballkamera Wand: Abstand >= 200"), WP.Length >= 199.9f);
	}

	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	return true;
}

// --- P16: Autokamera relativ zum Auto, Flips, Schwenken, Uebergang ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraRigCarCameraMotion, TEXT("Blechfussball.Camera.CarCameraMotion"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraRigCarCameraMotion::RunTest(const FString& Parameters)
{
	constexpr float D = 270.f, H = 110.f;
	const FQuat Flat = FQuat::Identity;
	auto YawOf = [](const FVector& V) { return FMath::RadiansToDegrees(FMath::Atan2((float)V.Y, (float)V.X)); };

	// Geradeaus 0..2300 uu/s mit wechselnder Bildzeit: Kamera steht relativ zum Auto still.
	{
		BFCameraRig::FCarCameraState S;
		FVector Pos(-4000.f, 0.f, 40.f);
		FVector First = FVector::ZeroVector;
		float Speed = 0.f, MaxShift = 0.f;
		for (int32 i = 0; i < 240; ++i)
		{
			const float Dt = (i % 3 == 0) ? 0.016f : 0.008f;
			Speed = FMath::Min(2300.f, Speed + 1500.f * Dt);
			Pos.X += Speed * Dt;
			const auto P = BFCameraRig::UpdateCarCamera(S, Pos, Flat, FVector::ZeroVector, true, D, H, 0.f, Dt);
			const FVector Off = P.Position - Pos;
			if (i == 0) First = Off;
			MaxShift = FMath::Max(MaxShift, (float)(Off - First).Size());
		}
		TestTrue(FString::Printf(TEXT("Tempo versetzt die Kamera nicht (max %.3f uu, vorher bis 230)"), MaxShift), MaxShift <= 1.f);
	}

	// Flips (vorwaerts, seitlich, diagonal): Blickrichtung bleibt, nach der Landung kein Sprung.
	for (const FVector& Axis : { FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f), FVector(1.f, 1.f, 0.f).GetSafeNormal(), FVector(-1.f, 1.f, 0.f).GetSafeNormal() })
	{
		BFCameraRig::FCarCameraState S;
		const FVector Pos(0.f, 0.f, 300.f);
		const float Dt = 1.f / 120.f;
		BFCameraRig::UpdateCarCamera(S, Pos, Flat, FVector::ZeroVector, true, D, H, 0.f, Dt);
		float MaxYaw = 0.f, MaxStep = 0.f, Last = 0.f;
		const float Rate = 2.f * PI / 0.65f;
		for (int32 i = 1; i <= 160; ++i)
		{
			const float T = i * Dt;
			const bool bFlip = T < 0.65f;
			const FQuat Q = bFlip ? FQuat(Axis, Rate * T) : Flat;
			const auto P = BFCameraRig::UpdateCarCamera(S, Pos, Q, bFlip ? Axis * Rate : FVector::ZeroVector, T > 0.9f, D, H, 0.f, Dt);
			const float Yaw = YawOf(P.LookDir);
			MaxYaw = FMath::Max(MaxYaw, FMath::Abs(Yaw));
			MaxStep = FMath::Max(MaxStep, FMath::Abs(BFCameraRig::WrapAngleDeg(Yaw - Last)));
			Last = Yaw;
		}
		TestTrue(FString::Printf(TEXT("Flip um (%.1f/%.1f): Blick bleibt (max %.2f Grad, Schritt %.2f)"), Axis.X, Axis.Y, MaxYaw, MaxStep), MaxYaw < 3.f && MaxStep < 1.f);
	}

	// Landung nach 180-Grad-Drehung: nach 1 s hinter dem Auto, ohne durch das Auto zu fahren.
	{
		BFCameraRig::FCarCameraState S;
		const FVector Pos(0.f, 0.f, 40.f);
		const FQuat Back(FVector::UpVector, FMath::DegreesToRadians(179.f));
		const float Dt = 1.f / 120.f;
		BFCameraRig::UpdateCarCamera(S, Pos, Flat, FVector::ZeroVector, true, D, H, 0.f, Dt);
		float MinDist = 1e9f;
		BFCameraRig::FCameraPose P;
		for (int32 i = 0; i < 120; ++i)
		{
			P = BFCameraRig::UpdateCarCamera(S, Pos, Back, FVector::ZeroVector, true, D, H, 0.f, Dt);
			MinDist = FMath::Min(MinDist, (float)(P.Position - Pos).Size());
		}
		const float Rest = FMath::Abs(BFCameraRig::WrapAngleDeg(YawOf(P.LookDir) - 179.f));
		TestTrue(FString::Printf(TEXT("Gedrehte Landung: nach 1 s hinter dem Auto (Rest %.3f Grad)"), Rest), Rest < 1.f);
		TestTrue(FString::Printf(TEXT("Gedrehte Landung: Abstand bleibt (min %.1f uu)"), MinDist), MinDist > 250.f);
	}

	// Rechter Stick: 0 aendert nichts; Ausschlaege bleiben in der Arena und beim Auto.
	{
		const float Dt = 1.f / 120.f;
		for (const FVector& Pos : { FVector(0.f, 0.f, 40.f), FVector(0.f, BFConfig::FieldHalfWidth - 100.f, 40.f), FVector(BFConfig::FieldHalfLength - 150.f, 2000.f, 40.f) })
		{
			BFCameraRig::FCarCameraState S;
			const auto P0 = BFCameraRig::UpdateCarCamera(S, Pos, Flat, FVector::ZeroVector, true, D, H, 0.f, Dt);
			auto P = P0;
			BFCameraRig::ApplySwivel(P, 0.f, 0.f, false);
			TestTrue(TEXT("Schwenken 0/0 aendert nichts"), P.Position == P0.Position && P.LookDir == P0.LookDir);
			bool bInside = true, bFinite = true;
			float MinDist = 1e9f;
			for (float Yaw = -150.f; Yaw <= 150.f; Yaw += 10.f)
				for (float Pitch = -35.f; Pitch <= 35.f; Pitch += 7.f)
				{
					P = P0;
					BFCameraRig::ApplySwivel(P, Yaw, Pitch, false);
					bInside &= BFCameraRig::InsideArena(P.Position);
					bFinite &= !P.Position.ContainsNaN() && FMath::IsNearlyEqual((float)P.LookDir.Size(), 1.f, 1e-3f);
					MinDist = FMath::Min(MinDist, (float)(P.Position - Pos).Size());
				}
			TestTrue(FString::Printf(TEXT("Schwenken bei (%.0f/%.0f): in der Arena, endlich"), Pos.X, Pos.Y), bInside && bFinite);
			TestTrue(FString::Printf(TEXT("Schwenken bei (%.0f/%.0f): Abstand min %.1f uu"), Pos.X, Pos.Y, MinDist), MinDist > 100.f);
			if (Pos.Y == 0.f)
			{
				P = P0;
				BFCameraRig::ApplySwivel(P, 90.f, 0.f, false);
				TestTrue(TEXT("Stick rechts -> Blick nach rechts (+Y)"), P.LookDir.Y > 0.8f);
				P = P0;
				BFCameraRig::ApplySwivel(P, 0.f, 30.f, false);
				TestTrue(TEXT("Stick hoch -> Blick nach oben"), P.LookDir.Z > P0.LookDir.Z + 0.3f);
			}
		}
	}

	// Uebergang: Enden exakt, unterwegs um das Auto herum.
	{
		const FVector A(-270.f, 0.f, 110.f), B(260.f, 30.f, 150.f);
		TestTrue(TEXT("Uebergang Anfang/Ende"), (BFCameraRig::BlendOrbit(A, B, 0.f) - A).Size() < 0.1f && (BFCameraRig::BlendOrbit(A, B, 1.f) - B).Size() < 0.1f);
		float MinDist = 1e9f;
		for (float T = 0.f; T <= 1.f; T += 0.05f) MinDist = FMath::Min(MinDist, (float)BFCameraRig::BlendOrbit(A, B, T).Size());
		TestTrue(TEXT("Uebergang faehrt nicht durch das Auto"), MinDist > 280.f);
	}

	TestTrue(TEXT("Steifheit 1: Abstand unabhaengig vom Tempo"), BFCameraRig::StiffnessScale(1.f, 2300.f) == 1.f);
	TestTrue(TEXT("Steifheit 0: Stand 1,0, Hoechsttempo 1,4"), BFCameraRig::StiffnessScale(0.f, 0.f) == 1.f && FMath::IsNearlyEqual(BFCameraRig::StiffnessScale(0.f, 2300.f), 1.4f, 1e-4f));
	return true;
}