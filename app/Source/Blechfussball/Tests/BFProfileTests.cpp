// P12: Physik-/Ansicht-Profile (rl_nah Standard, custom alt).
// Parser + Profil-Daten + effektive RocketSim-Werte (Ball 30, Gravity -650,
// Restitution 0,6, BallHitScale 1,0) + Hitbox-/Traegheit-Diagnose per
// GetCarHitbox / GetCarInvInertiaDiag. Weltfrei ausser BFRS-Arenen.
#include "../BFArenaGeometry.h"
#include "../BFConfig.h"
#include "../BFProfile.h"
#include "BFRocketSim.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFProfileRLNah, TEXT("Blechfussball.Profile.RLNah"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFProfileRLNah::RunTest(const FString& Parameters)
{
	// --- Parser (token-genau wie BFPhysics.h/BFDebug.cpp) ---
	bool bUnknown = false;
	TestTrue(TEXT("ohne Profile -> RLNah"), BFParsePhysicsProfileFromCommandLine(TEXT("-autobot -physics=rocketsim"), &bUnknown) == EBFPhysicsProfile::RLNah && !bUnknown);
	TestTrue(TEXT("-bf.Profile=rl_nah -> RLNah"), BFParsePhysicsProfileFromCommandLine(TEXT("-bf.Profile=rl_nah"), &bUnknown) == EBFPhysicsProfile::RLNah && !bUnknown);
	TestTrue(TEXT("-bf.Profile=custom -> Custom"), BFParsePhysicsProfileFromCommandLine(TEXT("-bf.Profile=custom"), &bUnknown) == EBFPhysicsProfile::Custom && !bUnknown);
	TestTrue(TEXT("-bf .Profile=custom (URL-Fragment) -> Custom"), BFParsePhysicsProfileFromCommandLine(TEXT("-physics=rocketsim -bf .Profile=custom"), &bUnknown) == EBFPhysicsProfile::Custom && !bUnknown);
	TestTrue(TEXT("nacktes Profile=custom -> Custom"), BFParsePhysicsProfileFromCommandLine(TEXT("Profile=custom"), &bUnknown) == EBFPhysicsProfile::Custom && !bUnknown);
	TestTrue(TEXT("-BF.PROFILE=RL_NAH (Groeschreibung) -> RLNah"), BFParsePhysicsProfileFromCommandLine(TEXT("-BF.PROFILE=RL_NAH"), &bUnknown) == EBFPhysicsProfile::RLNah && !bUnknown);
	TestTrue(TEXT("-bf.Profile=CUSTOM (Groeschreibung) -> Custom"), BFParsePhysicsProfileFromCommandLine(TEXT("-bf.Profile=CUSTOM"), &bUnknown) == EBFPhysicsProfile::Custom && !bUnknown);
	bUnknown = false;
	TestTrue(TEXT("unbekannt -> RLNah + bOutUnknown"), BFParsePhysicsProfileFromCommandLine(TEXT("-bf.Profile=foo"), &bUnknown) == EBFPhysicsProfile::RLNah && bUnknown);
	TestTrue(TEXT("fremder Prefix (x.Profile=custom) ignoriert -> RLNah"), BFParsePhysicsProfileFromCommandLine(TEXT("x.Profile=custom")) == EBFPhysicsProfile::RLNah);

	// --- Profil-Daten ---
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	{
		const FBFPhysicsProfileData& D = GetBFPhysicsProfileData();
		TestTrue(TEXT("rl_nah: Name"), D.Name == TEXT("rl_nah"));
		TestTrue(TEXT("rl_nah: HitboxMode 2 (Compound)"), D.HitboxMode == 2);
		TestTrue(TEXT("rl_nah: CarVisualScale 0.7"), FMath::IsNearlyEqual(D.CarVisualScale, 0.7f, 1e-4f));
		TestTrue(TEXT("rl_nah: Kamera 270/110/110"), FMath::IsNearlyEqual(D.CameraDistance, 270.f, 1e-4f) && FMath::IsNearlyEqual(D.CameraHeight, 110.f, 1e-4f) && FMath::IsNearlyEqual(D.CameraFov, 110.f, 1e-4f));
		TestTrue(TEXT("BFPhysicsProfileName(RLNah) = rl_nah"), BFPhysicsProfileName(EBFPhysicsProfile::RLNah) == TEXT("rl_nah"));
	}
	SetBFPhysicsProfile(EBFPhysicsProfile::Custom);
	{
		const FBFPhysicsProfileData& D = GetBFPhysicsProfileData();
		TestTrue(TEXT("custom: Name"), D.Name == TEXT("custom"));
		TestTrue(TEXT("custom: HitboxMode 1"), D.HitboxMode == 1);
		TestTrue(TEXT("custom: CarVisualScale 1.1"), FMath::IsNearlyEqual(D.CarVisualScale, 1.1f, 1e-4f));
		TestTrue(TEXT("custom: Kamera 650/303.6/80.5"), FMath::IsNearlyEqual(D.CameraDistance, 650.f, 1e-4f) && FMath::IsNearlyEqual(D.CameraHeight, 303.6f, 1e-4f) && FMath::IsNearlyEqual(D.CameraFov, 80.5f, 1e-4f));
		TestTrue(TEXT("BFPhysicsProfileName(Custom) = custom"), BFPhysicsProfileName(EBFPhysicsProfile::Custom) == TEXT("custom"));
	}
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);

	// --- Effektive RocketSim-Werte fuer rl_nah (P12e: Compound-Hitbox, RL-Skalierungen 1.0) ---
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
	BFRS::SetHitboxMode(GetBFPhysicsProfileData().HitboxMode); // rl_nah: 2 (Compound)
	FVector InvRef = FVector::ZeroVector;
	{
		FString ArenaError;
		const int32 Arena = BFRS::CreateArena(120.f, &ArenaError);
		if (!TestTrue(TEXT("Arena rl_nah"), Arena >= 0)) { AddInfo(TEXT("Arena-Fehler: ") + ArenaError); return false; }
		BFRS::FBFRSMutatorConfig Eff;
		if (TestTrue(TEXT("GetEffectiveMutatorConfig (rl_nah)"), BFRS::GetEffectiveMutatorConfig(Arena, Eff)))
		{
			AddInfo(FString::Printf(TEXT("rl_nah Eff: BallMass=%.4f GravityZ=%.2f Restitution=%.4f BallHitScale=%.4f GoalBaseThresholdY=%.2f"), Eff.BallMass, Eff.Gravity.Z, Eff.BallWorldRestitution, Eff.BallHitExtraForceScale, Eff.GoalBaseThresholdY));
			TestTrue(TEXT("BallMass = 30"), FMath::IsNearlyEqual(Eff.BallMass, 30.f, 1e-3f));
			TestTrue(TEXT("Gravity.Z = -650"), FMath::IsNearlyEqual(Eff.Gravity.Z, -650.f, 0.5f));
			TestTrue(TEXT("BallWorldRestitution = 0.6"), FMath::IsNearlyEqual(Eff.BallWorldRestitution, 0.6f, 0.002f));
			TestTrue(TEXT("BallHitExtraForceScale = 1.0"), FMath::IsNearlyEqual(Eff.BallHitExtraForceScale, 1.0f, 1e-4f));
			TestTrue(TEXT("GoalBaseThresholdY = 5892.25"), FMath::IsNearlyEqual(Eff.GoalBaseThresholdY, 5892.25f, 0.01f));
		}
		const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
		if (TestTrue(TEXT("AddOctaneCar (rl_nah, Modus 2)"), Car >= 0))
		{
			// P12g/P12h: Modus 2 = formnahe konvexe Huelle; GetCarHitbox liefert die
			// Diagnose-Bounding-Box, GetCarHullPoints die 10 Huellpunkte, die exakt
			// BFConfig::BFGetShapeHullVertices entsprechen muessen.
			FVector WantVerts[BFConfig::ShapeHullVertexCount];
			BFConfig::BFGetShapeHullVertices(WantVerts);
			FVector Size, Offset;
			if (TestTrue(TEXT("GetCarHitbox (rl_nah)"), BFRS::GetCarHitbox(Arena, Car, Size, Offset)))
			{
				AddInfo(FString::Printf(TEXT("rl_nah Huellen-BBox: Size=(%.3f, %.3f, %.3f) Offset=(%.3f, %.3f, %.3f)"), Size.X, Size.Y, Size.Z, Offset.X, Offset.Y, Offset.Z));
				TestTrue(TEXT("rl_nah Huellen-BBox 133 x 68 x 33.7, Versatz 13.9/0/18.25"),
					(Size - FVector(BFConfig::ShapeHullBBoxSizeX, BFConfig::ShapeHullBBoxSizeY, BFConfig::ShapeHullBBoxSizeZ)).Size() < 0.01f &&
					(Offset - FVector(BFConfig::ShapeHullBBoxOffsetX, BFConfig::ShapeHullBBoxOffsetY, BFConfig::ShapeHullBBoxOffsetZ)).Size() < 0.01f);
			}
			TArray<FVector> HullPoints;
			if (TestTrue(TEXT("GetCarHullPoints (rl_nah)"), BFRS::GetCarHullPoints(Arena, Car, HullPoints)))
			{
				TestTrue(TEXT("rl_nah: 10 Huellpunkte (5 Profilpunkte x 2)"), HullPoints.Num() == BFConfig::ShapeHullVertexCount);
				for (int32 v = 0; v < BFConfig::ShapeHullVertexCount && v < HullPoints.Num(); ++v)
				{
					TestTrue(FString::Printf(TEXT("rl_nah Huellpunkt %d == BFConfig"), v), (HullPoints[v] - WantVerts[v]).Size() < 0.01f);
				}
			}
			TArray<FVector> ExtraSizes, ExtraOffsets;
			if (TestTrue(TEXT("GetCarExtraHitboxes (rl_nah)"), BFRS::GetCarExtraHitboxes(Arena, Car, ExtraSizes, ExtraOffsets)))
			{
				TestTrue(TEXT("rl_nah: keine Extra-Boxen in der Huellen-Hitbox"), ExtraSizes.Num() == 0 && ExtraOffsets.Num() == 0);
			}
			if (TestTrue(TEXT("GetCarInvInertiaDiag (rl_nah)"), BFRS::GetCarInvInertiaDiag(Arena, Car, InvRef)))
			{
				AddInfo(FString::Printf(TEXT("rl_nah invInertiaDiag: (%.6f, %.6f, %.6f)"), InvRef.X, InvRef.Y, InvRef.Z));
				TestTrue(TEXT("invInertiaDiag Modus 2 (Compound) ~ Octane-Referenz +-1%"),
					FMath::Abs(InvRef.X - 0.018564f) <= 0.01f * 0.018564f &&
					FMath::Abs(InvRef.Y - 0.010434f) <= 0.01f * 0.010434f &&
					FMath::Abs(InvRef.Z - 0.007582f) <= 0.01f * 0.007582f);
			}
		}
		BFRS::DestroyArena(Arena);
	}

	// --- custom: grosse Hitbox, aber Octane-Traegheit ---
	{
		SetBFPhysicsProfile(EBFPhysicsProfile::Custom);
		BFRS::SetHitboxMode(GetBFPhysicsProfileData().HitboxMode); // custom: 1
		FString ArenaError;
		const int32 Arena = BFRS::CreateArena(120.f, &ArenaError);
		if (TestTrue(TEXT("Arena custom"), Arena >= 0))
		{
			const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
			if (TestTrue(TEXT("AddOctaneCar (custom, Modus 1)"), Car >= 0))
			{
				FVector Size, Offset;
				if (TestTrue(TEXT("GetCarHitbox (custom)"), BFRS::GetCarHitbox(Arena, Car, Size, Offset)))
				{
					AddInfo(FString::Printf(TEXT("custom Hitbox: Size=(%.3f, %.3f, %.3f) Offset=(%.3f, %.3f, %.3f)"), Size.X, Size.Y, Size.Z, Offset.X, Offset.Y, Offset.Z));
					TestTrue(TEXT("custom-Hitbox 209 x 116.6 x 57.1"), (Size - FVector(209.f, 116.6f, 57.1f)).Size() < 0.01f);
					TestTrue(TEXT("custom-Hitbox-Versatz 13.876/0/43.95"), (Offset - FVector(13.876f, 0.f, 43.95f)).Size() < 0.01f);
				}
				FVector Inv1;
				if (TestTrue(TEXT("GetCarInvInertiaDiag (custom)"), BFRS::GetCarInvInertiaDiag(Arena, Car, Inv1)) && InvRef.X > 0.f && InvRef.Y > 0.f && InvRef.Z > 0.f)
				{
					AddInfo(FString::Printf(TEXT("custom invInertiaDiag: (%.6f, %.6f, %.6f)"), Inv1.X, Inv1.Y, Inv1.Z));
					TestTrue(TEXT("custom invInertiaDiag == Octane-Referenz +-1%"),
						FMath::Abs(Inv1.X - InvRef.X) <= 0.01f * InvRef.X &&
						FMath::Abs(Inv1.Y - InvRef.Y) <= 0.01f * InvRef.Y &&
						FMath::Abs(Inv1.Z - InvRef.Z) <= 0.01f * InvRef.Z);
				}
			}
			BFRS::DestroyArena(Arena);
		}
		else AddInfo(TEXT("Arena-Fehler: ") + ArenaError);
	}

	// --- Zustand zurueck auf rl_nah / Standard ---
	SetBFPhysicsProfile(EBFPhysicsProfile::RLNah);
	BFRS::SetBallMassScale(1.0f);
	BFRS::SetGravityScale(1.0f);
	BFRS::SetBallHitScale(1.0f);
	BFRS::SetHitboxMode(BFConfig::HitboxModeDefault);
	TestTrue(TEXT("Profil nach Test wieder rl_nah"), GetBFPhysicsProfile() == EBFPhysicsProfile::RLNah);
	return true;
}
