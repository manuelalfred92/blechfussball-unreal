// P9-Fahrtest-Feedback 9/11 + P11-2 + P11-3 + P12: Kamera-Orbitzentrum = ruhiger
// Punkt SimPos + (0,0,CenterZRuntime) in der Welt-Hochachse (nicht die Modellmitte,
// sonst wackelt sie bei Flips). P11-2 Modus 1 (-bf.CarPivot=1): Actor-Ursprung
// = angezeigte SimPos, Sicht-Kinder mit lokalem CarVisualOffset =
// (13,876, 0, CenterZRuntime): Welt = SimPos + Rot*(CarVisualOffset + V). Modus 0:
// Actor = Sichtmitte (SimPos + (0,0,CenterZRuntime) Welt-Hochachse), Kinder ohne
// Versatz: Welt = Sichtmitte + Rot*V. Debug-Hitbox/-Raeder: SimPos + Rot*S
// in beiden Modi, ohne Ausgleich. P12: Sichtmassstab/CenterZ aus dem Profil
// (rl_nah: pro Achse in die Octane-Hitbox -> CenterZ ~14,176; custom: 1,1 -> 27,76; Unterkante bleibt auf dem Boden).
// Weltfrei: nur BFConfig-Helfer + BFParseCarPivotFromCommandLine.
#include "../BFConfig.h"
#include "../BFDebug.h"
#include "../BFProfile.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraOrbitCenter, TEXT("Blechfussball.Camera.OrbitCenter"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFCameraOrbitCenter::RunTest(const FString& Parameters)
{
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	const float RLCenterZ = BFConfig::BFCarVisualCenterZRuntime();
	const float RLSX = BFConfig::BFCarVisualScaleXRuntime();
	const float RLSY = BFConfig::BFCarVisualScaleYRuntime();
	const float RLSZ = BFConfig::BFCarVisualScaleZRuntime();
	TestTrue(TEXT("rl_nah: CarVisualScaleRuntime = 0.7 (Profilwert)"), FMath::Abs(BFConfig::BFCarVisualScaleRuntime() - 0.7f) < 1e-3f);
	TestTrue(TEXT("rl_nah: Sicht-Skalen passen zur Octane-Hitbox (Laenge 120,507 / Breite 86,699 / Oberkante 57,095 ueber Boden)"),
		FMath::Abs(190.f * RLSX - BFConfig::OctaneHitboxLength) < 1e-3f &&
		FMath::Abs(97.2f * RLSY - BFConfig::OctaneHitboxWidth) < 1e-3f &&
		FMath::Abs(74.51f * RLSZ - (BFConfig::OctaneHitboxMaxZ - BFConfig::OctaneFloorZ)) < 1e-3f);
	TestTrue(TEXT("rl_nah: CarVisualCenterZRuntime = 40,7*SZ + OctaneFloorZ (~14,18)"), FMath::Abs(RLCenterZ - (40.7f * RLSZ + BFConfig::OctaneFloorZ)) < 1e-3f);
	TestTrue(TEXT("rl_nah: CarVisualOffset = (13.876, 0, CenterZRuntime)"),
		(BFConfig::BFCarVisualOffset() - FVector(13.876f, 0.f, RLCenterZ)).Size() < 1e-3f);
	TestTrue(TEXT("CarVisualCenterX = 0.0"), FMath::Abs(BFConfig::CarVisualCenterX - 0.f) < 1e-4f);
	TestTrue(TEXT("CarVisualCenterY = 0.0"), FMath::Abs(BFConfig::CarVisualCenterY - 0.f) < 1e-4f);
	// Compile-time Konstanten bleiben die custom-Referenz.
	TestTrue(TEXT("CarVisualCenterZ (custom-Referenz) = 27.76"), FMath::Abs(BFConfig::CarVisualCenterZ - 27.76f) < 1e-4f);
	TestTrue(TEXT("CarVisualScale (custom-Referenz) = 1.1"), FMath::Abs(BFConfig::CarVisualScale - 1.1f) < 1e-4f);
	TestTrue(TEXT("VisualHitbox = 209 x 116.6 x 57.1 (P11-3)"),
		FMath::Abs(BFConfig::VisualHitboxLength - 209.f) < 1e-4f &&
		FMath::Abs(BFConfig::VisualHitboxWidth - 116.6f) < 1e-4f &&
		FMath::Abs(BFConfig::VisualHitboxHeight - 57.1f) < 1e-4f);
	TestTrue(TEXT("VisualHitbox-Versatz = 13.876/0/43.95, Kanten 15.4/72.5 (P11-3)"),
		FMath::Abs(BFConfig::VisualHitboxOffsetX - 13.876f) < 1e-4f &&
		FMath::Abs(BFConfig::VisualHitboxOffsetZ - 43.95f) < 1e-4f &&
		FMath::Abs(BFConfig::VisualHitboxMinZ - 15.4f) < 1e-3f &&
		FMath::Abs(BFConfig::VisualHitboxMaxZ - 72.5f) < 1e-3f);
	TestTrue(TEXT("CarVisualBottomZ = -40.7"), FMath::Abs(BFConfig::CarVisualBottomZ - (-40.7f)) < 1e-4f);

	// Sichtmitte = SimPos + (0,0,CenterZRuntime): Offset nur in +Z, X/Y unveraendert.
	{
		const FVector SimPos(1000.f, -2000.f, 18.f);
		const FVector Center = BFConfig::BFCameraOrbitCenter(SimPos);
		TestTrue(TEXT("Center = SimPos + (0,0,CenterZRuntime) (rl_nah)"), (Center - FVector(1000.f, -2000.f, 18.f + RLCenterZ)).Size() < 1e-3f);
		TestTrue(TEXT("|Center - SimPos| = CenterZRuntime (rl_nah)"), FMath::Abs((Center - SimPos).Size() - RLCenterZ) < 1e-3f);
		// Modus 0: Actor-Ursprung = dieselbe Sichtmitte.
		TestTrue(TEXT("BFCarVisualOrigin == BFCameraOrbitCenter"), (BFConfig::BFCarVisualOrigin(SimPos) - Center).Size() < 1e-4f);
		TestTrue(TEXT("BFCarActorOrigin(0) == Sichtmitte"), (BFConfig::BFCarActorOrigin(SimPos, false) - Center).Size() < 1e-4f);
		TestTrue(TEXT("BFCarActorOrigin(1) == SimPos"), (BFConfig::BFCarActorOrigin(SimPos, true) - SimPos).Size() < 1e-4f);
	}

	// Der Offset haengt nicht von der Auto-Lage ab (Welt-Hochachse): die
	// Sichtmitte bleibt beim Kippen/Rollen/Fliegen an derselben Stelle
	// ueber SimPos, statt um SimPos zu kreisen.
	{
		const FVector SimPos(0.f, 0.f, 17.01f);
		const FVector Center = BFConfig::BFCameraOrbitCenter(SimPos);
		TestTrue(TEXT("Sichtmitte fest in Z (SimPos.Z + CenterZRuntime)"), FMath::Abs(Center.Z - (17.01f + RLCenterZ)) < 1e-3f);
		TestTrue(TEXT("Sichtmitte keine X/Y-Verschiebung"), FMath::Abs(Center.X) < 1e-4f && FMath::Abs(Center.Y) < 1e-4f);
	}

	// P9-Feedback 11 / P11-2: Weltpunkt des Modells in allen Lagen.
	// Modus 1: SimPos + Rot*(Versatz + V); Modus 0: Sichtmitte + Rot*V.
	{
		const FVector SimPos(100.f, -50.f, 17.01f);
		const FQuat Rots[4] = {
			FQuat::Identity, // Boden
			FQuat(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(37.f)),
			FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(90.f)),
			FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(180.f)), // Flip
		};
		// Laufzeit-Massstab (rl_nah 0,7) - die Geometrie wird in BFCarActor mit VS gebacken.
		const float VS = BFConfig::BFCarVisualScaleRuntime();
		const FVector Vs[] = {
			FVector(95.f * VS, 0.f, 0.f),          // Nase
			FVector(0.f, 39.24f * VS, -25.71f * VS),    // Nutzer-Rad
			FVector(0.f, 0.f, 40.68f * VS),         // Dach
			FVector(0.f, 0.f, BFConfig::CarVisualBottomZ * VS), // Unterkante
		};
		for (const FQuat& Rot : Rots)
		{
			// Orbitzentrum / Kamera ist in beiden Modi und allen Lagen
			// SimPos + (0,0,CenterZRuntime) in Welt-Hochachse.
			TestTrue(TEXT("Orbitzentrum lage- und modusunabhaengig SimPos+(0,0,CenterZRuntime)"),
				(BFConfig::BFCameraOrbitCenter(SimPos) - (SimPos + FVector(0.f, 0.f, RLCenterZ))).Size() < 1e-4f);
			for (const FVector& V : Vs)
			{
				const FVector ExpectNew = SimPos + Rot.RotateVector(BFConfig::BFCarVisualOffset() + V);
				TestTrue(TEXT("Modus 1: Welt = SimPos + Rot*(Versatz + V)"),
					(BFConfig::BFCarVisualWorldPoint(SimPos, Rot, V, true) - ExpectNew).Size() < 1e-3f);
				const FVector ExpectOld = BFConfig::BFCarVisualOrigin(SimPos) + Rot.RotateVector(V);
				TestTrue(TEXT("Modus 0: Welt = Sichtmitte + Rot*V"),
					(BFConfig::BFCarVisualWorldPoint(SimPos, Rot, V, false) - ExpectOld).Size() < 1e-3f);
			}
		}
	}

	// Modellunterkante (V = (0,0,-40,7*VS) relativ zur Modellmitte) auf der Fahrflaeche:
	// Abstand entlang der Fahrzeug-Hochachse zur Ebene durch SimPos + Rot*(0,0,-17,01)
	// (OctaneFloorZ) ist 0, Vorwaertsversatz 13,876. Boden, Wand, Decke und Flip.
	const FVector BottomLocal(0.f, 0.f, BFConfig::CarVisualBottomZ * BFConfig::BFCarVisualScaleZRuntime());
	{
		struct Case { const TCHAR* Name; FVector SimPos; FQuat Rot; };
		const Case Cases[] = {
			{ TEXT("Boden"), FVector(100.f, -50.f, 17.01f), FQuat::Identity },
			{ TEXT("Wand"), FVector(100.f, -BFConfig::FieldHalfWidth + 17.01f, 200.f), FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(-90.f)) },
			{ TEXT("Decke"), FVector(100.f, -50.f, BFConfig::FieldHeight - 17.01f), FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(180.f)) },
			{ TEXT("Flip"), FVector(100.f, -50.f, 17.01f), FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(180.f)) },
		};
		for (const Case& C : Cases)
		{
			const FVector Bottom = BFConfig::BFCarVisualWorldPoint(C.SimPos, C.Rot, BottomLocal, true);
			const FVector SurfacePoint = C.SimPos + C.Rot.RotateVector(FVector(0.f, 0.f, -17.01f));
			const FVector Normal = C.Rot.RotateVector(FVector(0.f, 0.f, 1.f));
			const FVector Fwd = C.Rot.RotateVector(FVector(1.f, 0.f, 0.f));
			TestTrue(FString::Printf(TEXT("%s: Modellunterkante auf Fahrflaeche (+/-1 uu)"), C.Name),
				FMath::Abs((Bottom - SurfacePoint).Dot(Normal)) < 1.f);
			TestTrue(FString::Printf(TEXT("%s: Unterkante versetzt um 13,876 nach vorn"), C.Name),
				FMath::Abs((Bottom - SurfacePoint).Dot(Fwd) - 13.876f) < 1.f);
		}
		// Absolute Koordinaten fuer die konkreten Flaechen:
		{
			const FVector BodenBottom = BFConfig::BFCarVisualWorldPoint(FVector(100.f, -50.f, 17.01f), FQuat::Identity, BottomLocal, true);
			TestTrue(TEXT("Boden: Unterkante Z = 0"), FMath::Abs(BodenBottom.Z) < 1.f);
			const FVector WandBottom = BFConfig::BFCarVisualWorldPoint(FVector(100.f, -BFConfig::FieldHalfWidth + 17.01f, 200.f), FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(-90.f)), BottomLocal, true);
			TestTrue(TEXT("Wand: Unterkante Y = -FieldHalfWidth (P11-6)"), FMath::Abs(WandBottom.Y + BFConfig::FieldHalfWidth) < 1.f);
			const FVector DeckeBottom = BFConfig::BFCarVisualWorldPoint(FVector(100.f, -50.f, BFConfig::FieldHeight - 17.01f), FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(180.f)), BottomLocal, true);
			TestTrue(TEXT("Decke: Unterkante Z = FieldHeight"), FMath::Abs(DeckeBottom.Z - BFConfig::FieldHeight) < 1.f);
		}
	}

	// Debug-Hitbox/-Raeder: Welt = SimPos + Rot*S direkt (beide Modi,
	// ohne Ausgleich). Pruefe die Octane-Hitbox-Ecke und ein Rad.
	{
		const FVector SimPos(100.f, -50.f, 17.01f);
		const FQuat Rot(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(90.f));
		const FVector Corner(BFConfig::OctaneHitboxMaxX, BFConfig::OctaneHitboxHalfWidth, BFConfig::OctaneHitboxMaxZ);
		TestTrue(TEXT("Debug-Hitbox-Ecke: Welt = SimPos + Rot*S"),
			(BFConfig::BFCarSimWorldPoint(SimPos, Rot, Corner) - (SimPos + Rot.RotateVector(Corner))).Size() < 1e-3f);
		const FVector Wheel(BFConfig::OctaneWheelFrontX, BFConfig::OctaneWheelFrontY, BFConfig::OctaneWheelFrontRadius + BFConfig::OctaneFloorZ);
		TestTrue(TEXT("Debug-Rad: Welt = SimPos + Rot*S"),
			(BFConfig::BFCarSimWorldPoint(SimPos, Rot, Wheel) - (SimPos + Rot.RotateVector(Wheel))).Size() < 1e-3f);
	}

	// custom: Sichtmassstab 1,1 / CenterZ 27,76, Orbitzentrum entsprechend.
	{
		SetBFPhysicsProfile(EBFPhysicsProfile::Custom);
		TestTrue(TEXT("custom: CarVisualScaleRuntime = 1.1"), FMath::Abs(BFConfig::BFCarVisualScaleRuntime() - 1.1f) < 1e-3f);
		TestTrue(TEXT("custom: Sicht-Skalen X/Y/Z = 1.1 (Einheitsmassstab)"),
			FMath::Abs(BFConfig::BFCarVisualScaleXRuntime() - 1.1f) < 1e-3f &&
			FMath::Abs(BFConfig::BFCarVisualScaleYRuntime() - 1.1f) < 1e-3f &&
			FMath::Abs(BFConfig::BFCarVisualScaleZRuntime() - 1.1f) < 1e-3f);
		TestTrue(TEXT("custom: CarVisualCenterZRuntime = 27.76"), FMath::Abs(BFConfig::BFCarVisualCenterZRuntime() - 27.76f) < 1e-3f);
		TestTrue(TEXT("custom: CarVisualOffset = (13.876, 0, 27.76)"),
			(BFConfig::BFCarVisualOffset() - FVector(13.876f, 0.f, 27.76f)).Size() < 1e-3f);
		const FVector SimPos(1000.f, -2000.f, 18.f);
		TestTrue(TEXT("custom: Center = SimPos + (0,0,27.76)"),
			(BFConfig::BFCameraOrbitCenter(SimPos) - FVector(1000.f, -2000.f, 18.f + 27.76f)).Size() < 1e-3f);
		SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	}

	// Schalter -bf.CarPivot=0|1 (Punkt wird von der Engine zerlegt).
	TestTrue(TEXT("-bf.CarPivot=1 -> 1"), BFParseCarPivotFromCommandLine(TEXT("-autobot -bf.CarPivot=1 -physics=rocketsim")) == 1);
	TestTrue(TEXT("-bf.CarPivot=0 -> 0"), BFParseCarPivotFromCommandLine(TEXT("-autobot -bf.CarPivot=0 -physics=rocketsim")) == 0);
	TestTrue(TEXT("-bf .CarPivot=0 (URL-Fragment) -> 0"), BFParseCarPivotFromCommandLine(TEXT("-physics=rocketsim -bf .CarPivot=0")) == 0);
	TestTrue(TEXT("-bf.CarPivot=2 -> 1 (nur 0 ist 0)"), BFParseCarPivotFromCommandLine(TEXT("-bf.CarPivot=2")) == 1);
	TestTrue(TEXT("-bf.CarPivot=abc -> Standard 1"), BFParseCarPivotFromCommandLine(TEXT("-bf.CarPivot=abc")) == 1);
	TestTrue(TEXT("ohne CarPivot -> Standard 1"), BFParseCarPivotFromCommandLine(TEXT("-autotrain -physics=rocketsim")) == 1);

	return true;
}
