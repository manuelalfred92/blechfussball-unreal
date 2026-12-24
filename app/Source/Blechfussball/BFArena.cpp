#include "BFArena.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PostProcessVolume.h"
#include "Materials/Material.h"
#include "Materials/MaterialParameters.h"
#include "BFConfig.h"

using namespace BFConfig;

static UMaterialInstanceDynamic* Paint(UWorld* World, FLinearColor Col, float Rough = 0.85f)
{
	// BasicShapeMaterial (nicht _Inst) wird vom Engine-Wuerfel referenziert und
	// ist damit auch im paketierten Shipping-Build sicher enthalten. Es hat nur
	// die Parameter Color + Roughness — "Glow" entsteht durch HDR-Farben (>1)
	// plus Bloom (PostProcessVolume in Build()).
	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (!Parent) Parent = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, World);
	if (!D) return nullptr;
	D->SetVectorParameterValue(TEXT("Color"), Col);
	D->SetScalarParameterValue(TEXT("Roughness"), Rough);
	return D;
}

static AActor* Box(UWorld* World, const FVector& Loc, const FVector& ScaleCm, FLinearColor Col, float YawDeg = 0.f, float PitchDeg = 0.f, float RollDeg = 0.f, float Rough = 0.85f, UMaterialInstanceDynamic** OutMat = nullptr)
{
	static int32 Seq = 0;
	FActorSpawnParameters SP;
	SP.Name = *FString::Printf(TEXT("BFBox%02d"), ++Seq);
	FTransform Xf(FRotator(PitchDeg, YawDeg, RollDeg), Loc, FVector::OneVector);
	// WICHTIG: AStaticMeshActor statt nacktem AActor — nur so traegt die
	// Spawn-Transform einen Root-Component und die Geometrie landet nicht
	// gestapelt im Weltursprung.
	AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Xf, SP);
	if (!A) return nullptr;
	UStaticMeshComponent* M = A->GetStaticMeshComponent();
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")))
		M->SetStaticMesh(Cube);
	M->SetRelativeScale3D(ScaleCm / 100.f); // Engine-Cube ist 100 cm pro Achse
	M->SetMobility(EComponentMobility::Movable);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->CastShadow = false; // Arena-Visuals (bes. Himmelsebene) duerfen kein Sonnenlicht blockieren
	if (OutMat) *OutMat = Paint(World, Col, Rough);
	M->SetMaterial(0, OutMat && *OutMat ? *OutMat : Paint(World, Col, Rough));
	return A;
}

static AActor* Cylinder(UWorld* World, const FVector& Loc, float Radius, float Height, FLinearColor Col, float YawDeg = 0.f, float Rough = 0.4f, UMaterialInstanceDynamic** OutMat = nullptr)
{
	static int32 Seq = 0;
	FActorSpawnParameters SP;
	SP.Name = *FString::Printf(TEXT("BFCyl%02d"), ++Seq);
	FTransform Xf(FRotator(0, YawDeg, 0), Loc, FVector::OneVector);
	AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Xf, SP);
	if (!A) return nullptr;
	UStaticMeshComponent* M = A->GetStaticMeshComponent();
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder")))
		M->SetStaticMesh(Cyl);
	M->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, Height / 100.f));
	M->SetMobility(EComponentMobility::Movable);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->CastShadow = false;
	if (OutMat) *OutMat = Paint(World, Col, Rough);
	M->SetMaterial(0, OutMat && *OutMat ? *OutMat : Paint(World, Col, Rough));
	return A;
}

void BFArena::Build(UWorld* World, TArray<FBFPadVisual>& OutPadVisuals)
{
	if (!World) return;
	const FLinearColor GrassDark(0.16f, 0.40f, 0.16f);
	const FLinearColor GrassLight(0.27f, 0.54f, 0.22f);
	const FLinearColor WallCol(0.72f, 0.80f, 0.88f);      // helle Wandpaneele
	const FLinearColor WallDark(0.52f, 0.62f, 0.73f);     // Paneelteilung
	const FLinearColor CeilCol(1.00f, 1.05f, 1.10f);    // helles Dach (wird vom Bounce-Fill von unten beleuchtet)
	const FLinearColor BlueCol(0.10f, 0.45f, 1.0f);
	const FLinearColor OrangeCol(1.0f, 0.55f, 0.08f);
	const FLinearColor WhiteCol(0.95f, 0.95f, 0.95f);
	const FLinearColor GoldCol(1.6f, 1.2f, 0.25f);       // HDR: leuchtende Goldkante
	const FLinearColor FrameCol(0.92f, 0.94f, 0.96f);     // heller Torrahmen
	const FLinearColor NetCol(0.16f, 0.18f, 0.22f);
	const FLinearColor SkyCol(0.20f, 2.05f, 2.70f);       // HDR-Tuerkis: niedriger Rotanteil haelt die Farbe nach dem Tonemapping saettigt

	// --- Boden: Rasen mit Mahdstreifen (zwei Gruentoeone) ---
	Box(World, FVector(0, 0, -25), FVector(FieldHalfLength * 2 + 400, FieldHalfWidth * 2 + 400, 50), GrassDark, 0.f, 0.f, 0.f, 0.95f);
	for (int32 i = 0; i < 10; ++i)
	{
		if (i % 2 == 0)
		{
			float Cx = -FieldHalfLength + 512.f + i * 1024.f;
			Box(World, FVector(Cx, 0, 2.f), FVector(1024, FieldHalfWidth * 2, 4), GrassLight, 0.f, 0.f, 0.f, 0.95f);
		}
	}
	// Team-Endzonen (dezent, unter den Streifen)
	Box(World, FVector(-(FieldHalfLength - 300), 0, 1.f), FVector(600, FieldHalfWidth * 2, 2), BlueCol, 0.f, 0.f, 0.f, 0.8f);
	Box(World, FVector(FieldHalfLength - 300, 0, 1.f), FVector(600, FieldHalfWidth * 2, 2), OrangeCol, 0.f, 0.f, 0.f, 0.8f);

	// --- Weiss Linien: Rand, Mittellinie, Mittelkreis, Torraaeume ---
	Box(World, FVector(0, 0, 4.f), FVector(60, FieldHalfWidth * 2, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
	const float Inset = 160.f;
	Box(World, FVector(0, -(FieldHalfWidth - Inset), 4.f), FVector(FieldHalfLength * 2 - Inset * 2, 60, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
	Box(World, FVector(0, FieldHalfWidth - Inset, 4.f), FVector(FieldHalfLength * 2 - Inset * 2, 60, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
	Box(World, FVector(-(FieldHalfLength - Inset), 0, 4.f), FVector(60, FieldHalfWidth * 2 - Inset * 2, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
	Box(World, FVector(FieldHalfLength - Inset, 0, 4.f), FVector(60, FieldHalfWidth * 2 - Inset * 2, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
	// Mittelkreis: weisser Ring (Aussenscheibe + innere Gruenscheibe)
	Cylinder(World, FVector(0, 0, 3.f), 1230.f, 3.f, WhiteCol, 0.f, 0.6f);
	Cylinder(World, FVector(0, 0, 4.f), 1170.f, 4.f, GrassLight, 0.f, 0.95f);
	Cylinder(World, FVector(0, 0, 4.f), 90.f, 4.f, WhiteCol, 0.f, 0.6f);
	// Torraum-Linien (je Seite: Querlinie + zwei Seitenlinien)
	for (float Side : {-1.f, 1.f})
	{
		float Lx = Side * (FieldHalfLength - 1000.f);
		Box(World, FVector(Lx, 0, 4.f), FVector(60, GoalHalfWidth * 2 + 600, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
		Box(World, FVector(Side * (FieldHalfLength - 500), -(GoalHalfWidth + 300), 4.f), FVector(1000, 60, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
		Box(World, FVector(Side * (FieldHalfLength - 500), GoalHalfWidth + 300, 4.f), FVector(1000, 60, 3), WhiteCol, 0.f, 0.f, 0.f, 0.6f);
	}

	// --- Seitenwaende (Y): helle Paneele + abwechselnde Akzentstreifen + Goldkante ---
	for (float Side : {-1.f, 1.f})
	{
		for (int32 i = 0; i < 8; ++i)
		{
			float Cx = -FieldHalfLength + 640.f + i * 1280.f;
			Box(World, FVector(Cx, Side * (FieldHalfWidth + 25), FieldHeight * 0.5f), FVector(1280, 50, FieldHeight), WallCol, 0.f, 0.f, 0.f, 0.55f);
			Box(World, FVector(Cx, Side * (FieldHalfWidth + 46), 420.f), FVector(1280, 60, 90), i % 2 == 0 ? BlueCol : OrangeCol, 0.f, 0.f, 0.f, 0.4f);
			if (i > 0)
				Box(World, FVector(Cx - 640.f, Side * (FieldHalfWidth + 46), FieldHeight * 0.5f), FVector(30, 60, FieldHeight), WallDark, 0.f, 0.f, 0.f, 0.55f);
		}
		Box(World, FVector(0, Side * (FieldHalfWidth + 46), FieldHeight - 35.f), FVector(FieldHalfLength * 2, 70, 70), GoldCol, 0.f, 0.f, 0.f, 0.35f);
	}
	// 45-Grad-Ecken + Goldkante
	for (float SX : {-1.f, 1.f}) for (float SY : {-1.f, 1.f})
	{
		float Ax = SX * (CornerSum - FieldHalfWidth);
		float Az = SY * (CornerSum - FieldHalfLength);
		FVector Mid((Ax + SX * FieldHalfLength) * 0.5f, (SY * FieldHalfWidth + Az) * 0.5f, FieldHeight * 0.5f);
		Mid.X += -SX * 35.f; Mid.Y += -SY * 35.f;
		float Len = FVector2D(SX * (FieldHalfLength - FMath::Abs(Ax)), SY * (FieldHalfWidth - FMath::Abs(Az))).Size() + 80.f;
		float Yaw = (SX > 0 && SY > 0) ? -45.f : (SX > 0 ? 45.f : (SY > 0 ? 135.f : -135.f));
		Box(World, Mid, FVector(Len, 50, FieldHeight), WallCol, Yaw, 0.f, 0.f, 0.55f);
		Box(World, FVector(Mid.X, Mid.Y, FieldHeight - 35.f), FVector(Len, 70, 70), GoldCol, Yaw, 0.f, 0.f, 0.35f);
	}
	// Stirnwaende mit Toroeffnung + Akzentstreifen + Goldkante
	for (float Side : {-1.f, 1.f})
	{
		FLinearColor TeamCol = Side > 0 ? OrangeCol : BlueCol;
		float SegW = FieldHalfWidth - GoalHalfWidth;
		for (float SZ : {-1.f, 1.f})
		{
			Box(World, FVector(Side * (FieldHalfLength + 25), SZ * (GoalHalfWidth + SegW * 0.5f), FieldHeight * 0.5f), FVector(50, SegW, FieldHeight), WallCol, 0.f, 0.f, 0.f, 0.55f);
			Box(World, FVector(Side * (FieldHalfLength + 46), SZ * (GoalHalfWidth + SegW * 0.5f), 420.f), FVector(60, SegW, 90), TeamCol, 0.f, 0.f, 0.f, 0.4f);
		}
		Box(World, FVector(Side * (FieldHalfLength + 25), 0, GoalHeight + (FieldHeight - GoalHeight) * 0.5f), FVector(50, GoalHalfWidth * 2, FieldHeight - GoalHeight), WallCol, 0.f, 0.f, 0.f, 0.55f);
		Box(World, FVector(Side * (FieldHalfLength + 46), 0, FieldHeight - 35.f), FVector(60, GoalHalfWidth * 2, 70), GoldCol, 0.f, 0.f, 0.f, 0.35f);
		// Torraum (Teamfarbe, etwas gedimmt)
		FLinearColor GoalCol = Side > 0 ? FLinearColor(0.85f, 0.45f, 0.08f) : FLinearColor(0.10f, 0.40f, 0.95f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth + 25), 0, GoalHeight * 0.5f), FVector(50, GoalHalfWidth * 2 + 100, GoalHeight), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth * 0.5f), -(GoalHalfWidth + 25), GoalHeight * 0.5f), FVector(GoalDepth, 50, GoalHeight), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth * 0.5f), GoalHalfWidth + 25, GoalHeight * 0.5f), FVector(GoalDepth, 50, GoalHeight), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth * 0.5f), 0, GoalHeight + 25), FVector(GoalDepth, GoalHalfWidth * 2, 50), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		// Heller Torrahmen
		Box(World, FVector(Side * (FieldHalfLength + 10), -GoalHalfWidth, GoalHeight * 0.5f), FVector(60, 60, GoalHeight), FrameCol, 0.f, 0.f, 0.f, 0.3f);
		Box(World, FVector(Side * (FieldHalfLength + 10), GoalHalfWidth, GoalHeight * 0.5f), FVector(60, 60, GoalHeight), FrameCol, 0.f, 0.f, 0.f, 0.3f);
		Box(World, FVector(Side * (FieldHalfLength + 10), 0, GoalHeight + 30), FVector(60, GoalHalfWidth * 2 + 60, 60), FrameCol, 0.f, 0.f, 0.f, 0.3f);
		// Netzlinien (nur Optik)
		float Nx = Side * (FieldHalfLength + GoalDepth - 15.f);
		for (float Ny = -GoalHalfWidth + 180.f; Ny < GoalHalfWidth; Ny += 180.f)
			Box(World, FVector(Nx, Ny, GoalHeight * 0.5f), FVector(12, 12, GoalHeight), NetCol, 0.f, 0.f, 0.f, 0.7f);
		for (float Nz = 160.f; Nz < GoalHeight; Nz += 160.f)
			Box(World, FVector(Nx, 0, Nz), FVector(12, GoalHalfWidth * 2, 12), NetCol, 0.f, 0.f, 0.f, 0.7f);
		for (float Tx = Side * (FieldHalfLength + 220.f); Tx < Side * (FieldHalfLength + GoalDepth - 100.f); Tx += Side * 220.f)
			Box(World, FVector(Tx, 0, GoalHeight - 15.f), FVector(12, GoalHalfWidth * 2, 12), NetCol, 0.f, 0.f, 0.f, 0.7f);
	}

	// --- Himmel + offenes Dach aus hellen Traegern (Licht + Himmel sichtbar) ---
	Box(World, FVector(0, 0, 3400.f), FVector(120000, 120000, 40), SkyCol, 0.f, 0.f, 0.f, 1.0f);
	for (float Y : {-4096.f, -2048.f, 0.f, 2048.f, 4096.f})
		Box(World, FVector(0, Y, FieldHeight + 30.f), FVector(FieldHalfLength * 2 + 400, 260, 120), CeilCol, 0.f, 0.f, 0.f, 0.6f);
	for (float X : {-5120.f, -2560.f, 0.f, 2560.f, 5120.f})
		Box(World, FVector(X, 0, FieldHeight + 90.f), FVector(260, FieldHalfWidth * 2 + 400, 120), CeilCol, 0.f, 0.f, 0.f, 0.6f);

	// --- Tribuehnen (3 Stufen je Seite) + bunte Zuschauerpunkte ---
	const FLinearColor StandCol(0.55f, 0.68f, 0.85f);     // heller als vorher: Tribuehnen fallen sonst in den Schatten
	const FLinearColor StandCol2(0.72f, 0.82f, 0.95f);
	const FLinearColor DotCols[] = {
		FLinearColor(0.9f, 0.3f, 0.25f), FLinearColor(0.25f, 0.5f, 0.95f), FLinearColor(0.95f, 0.85f, 0.3f),
		FLinearColor(0.95f, 0.95f, 0.95f), FLinearColor(0.2f, 0.85f, 0.8f), FLinearColor(0.55f, 0.3f, 0.85f),
		FLinearColor(0.95f, 0.55f, 0.2f), FLinearColor(0.35f, 0.8f, 0.4f) };
	uint32 Rng = 12345u;
	auto NextDot = [&]() { Rng = Rng * 1664525u + 1013904223u; return DotCols[(Rng >> 16) % UE_ARRAY_COUNT(DotCols)]; };
	for (int32 Tier = 0; Tier < 3; ++Tier)
	{
		float Zc = FieldHeight + 160.f + Tier * 260.f;
		float Top = Zc + 130.f;
		for (float S : {-1.f, 1.f})
		{
			Box(World, FVector(0, S * (FieldHalfWidth + 700.f + Tier * 650.f), Zc), FVector(FieldHalfLength * 2 + 1200, 500, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f);
			for (float X = -FieldHalfLength - 400.f; X <= FieldHalfLength + 400.f; X += 340.f)
				Box(World, FVector(X, S * (FieldHalfWidth + 700.f + Tier * 650.f), Top + 20.f), FVector(90, 90, 40), NextDot(), 0.f, 0.f, 0.f, 0.8f);
			Box(World, FVector(S * (FieldHalfLength + 700.f + Tier * 650.f), 0, Zc), FVector(500, FieldHalfWidth * 2 + 1200, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f);
			for (float Y = -FieldHalfWidth - 400.f; Y <= FieldHalfWidth + 400.f; Y += 340.f)
				Box(World, FVector(S * (FieldHalfLength + 700.f + Tier * 650.f), Y, Top + 20.f), FVector(90, 90, 40), NextDot(), 0.f, 0.f, 0.f, 0.8f);
		}
	}

	// --- Licht: warmer Tageslicht-Sun mit weichen Schatten + SkyLight-Fill ---
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(-55.f, -35.f, 0), FVector(0, 0, 8000), FVector::OneVector));
	if (Sun) if (auto* C = Sun->GetComponentByClass<UDirectionalLightComponent>())
	{
		C->Mobility = EComponentMobility::Movable;
		C->SetIntensity(3.2f);
		C->SetLightColor(FLinearColor(1.0f, 0.97f, 0.90f));
		C->bAffectsWorld = true;
		C->SetCastShadows(true);
	}
	// Bounce-Fill von unten: ein nach oben gerichteter Fuell-Sun beleuchtet alle
	// Unterseiten (Himmelsebene, Dachtraeger, Tribuehnen) gleichmaessig. Punktlichter
	// allein haben nur 60 m Radius und erreichen die ferne Himmelsflaeche nicht.
	ADirectionalLight* Bounce = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(90.f, 0.f, 0.f), FVector(0, 0, 0), FVector::OneVector));
	if (Bounce) if (auto* C = Bounce->GetComponentByClass<UDirectionalLightComponent>())
	{
		C->Mobility = EComponentMobility::Movable;
		C->SetIntensity(1.5f);
		C->SetLightColor(FLinearColor(0.78f, 0.95f, 1.0f));
		C->SetCastShadows(false);
	}
	// Zwei schraege Fuell-Lichter fuer die vertikalen Waende/Tribuehnenfronten
	// (steigen nach oben, treffen also nicht den Boden).
	for (float Yaw : {35.f, 215.f})
	{
		ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(22.f, Yaw, 0.f), FVector(0, 0, 0), FVector::OneVector));
		if (Fill) if (auto* C = Fill->GetComponentByClass<UDirectionalLightComponent>())
		{
			C->Mobility = EComponentMobility::Movable;
			C->SetIntensity(0.95f);
			C->SetLightColor(FLinearColor(0.82f, 0.93f, 1.0f));
			C->SetCastShadows(false);
		}
	}
	ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform(FRotator(0, 0, 0), FVector(0, 0, 4000), FVector::OneVector));
	if (Sky) if (auto* C = Sky->GetComponentByClass<USkyLightComponent>())
	{
		C->Mobility = EComponentMobility::Movable;
		C->SetIntensity(1.60f); // staerker: horizontalen Flaechen (Himmel/Dach/Tribuehnen) fehlt Sonnenlicht
		C->SetLightColor(FLinearColor(0.85f, 0.95f, 1.0f));
	}
	// Unter der Decke (Z=2044), sonst beleuchten sie nur das Dach.
	for (auto& P : {FVector(-4500, -3500, 1700), FVector(4500, -3500, 1700), FVector(-4500, 3500, 1700), FVector(4500, 3500, 1700)})
	{
		APointLight* L = World->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(FRotator(0, 0, 0), P, FVector::OneVector));
		if (L) if (auto* C = L->GetComponentByClass<UPointLightComponent>())
		{
			C->Mobility = EComponentMobility::Movable; // sonst ohne Lightmap-Bake unsichtbar
			C->SetIntensity(8000.f);
			C->SetAttenuationRadius(6000.f);
			C->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
		}
	}
	// Subtiles Bloom + etwas dunklere Belichtung (kein Auswaschen).
	if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity))
	{
		PPV->bUnbound = true;
		PPV->Priority = 0;
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = 0.20f;
		PPV->Settings.bOverride_BloomThreshold = true;
		PPV->Settings.BloomThreshold = 1.3f;
		PPV->Settings.bOverride_AutoExposureMinBrightness = true;
		PPV->Settings.AutoExposureMinBrightness = 1.5f; // EV100 fest; Min = Max deaktiviert Eye Adaptation
		PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
		PPV->Settings.AutoExposureMaxBrightness = 1.5f;
		PPV->Settings.bOverride_AutoExposureBias = true;
		PPV->Settings.AutoExposureBias = 0.0f;
	}

	// --- Wandfuss-Rampen (45 Grad, wie RL-Uebergang; nur Optik) ---
	{
		const FLinearColor RampCol(0.64f, 0.74f, 0.86f);
		const float RD = 90.f;
		for (float S : {-1.f, 1.f})
		{
			// Seitenwaende Y
			Box(World, FVector(0, S * (FieldHalfWidth - RD), RD), FVector(FieldHalfLength * 2, 255, 24), RampCol, 0.f, 0.f, S * 45.f, 0.55f);
			// Stirnwaende X ausserhalb der Toroeffnung
			float SegLen = FieldHalfWidth - (GoalHalfWidth + 40.f);
			float SegY = GoalHalfWidth + 40.f + SegLen * 0.5f;
			for (float SY : {-1.f, 1.f})
				Box(World, FVector(S * (FieldHalfLength - RD), SY * SegY, RD), FVector(255, SegLen, 24), RampCol, 0.f, S * 45.f, 0.f, 0.55f);
		}
	}
	// --- Boost-Pads (Positionen identisch zur Simulation): Ring + leuchtende Scheibe ---
	TArray<FVector> BigPads = {FVector(-4096,-3072,0), FVector(-4096,3072,0), FVector(0,-3584,0), FVector(0,3584,0), FVector(4096,-3072,0), FVector(4096,3072,0)};
	for (auto& P : BigPads)
	{
		FBFPadVisual V; V.Big = true; V.Phase = (float)(OutPadVisuals.Num() % 7) * 0.9f;
		V.BaseColor = FLinearColor(1.6f, 1.2f, 0.15f);
		V.RingColor = FLinearColor(2.2f, 1.7f, 0.3f);
		V.RingActor = Cylinder(World, P + FVector(0, 0, 3), PadBigVisualRadius * 1.30f, 6, V.RingColor, 0.f, 0.3f, &V.RingMat);
		V.Actor = Cylinder(World, P + FVector(0, 0, 15), PadBigVisualRadius, 26, V.BaseColor, 0.f, 0.25f, &V.PadMat);
		OutPadVisuals.Add(V);
	}
	const float Small[][2] = {
		{-4240,0},{-4184,-1792},{-4184,1792},{-3308,-940},{-3308,940},{-2816,0},
		{-2484,-3584},{-2484,3584},{-2300,-1788},{-2300,1788},{-1036,-2048},{-1036,2048},
		{-1024,0},{0,-1024},{0,1024},{1024,0},{1036,-2048},{1036,2048},
		{2300,-1788},{2300,1788},{2484,-3584},{2484,3584},{2816,0},{3308,-940},{3308,940},
		{4184,-1792},{4184,1792},{4240,0}
	};
	for (auto& S : Small)
	{
		FBFPadVisual V; V.Big = false; V.Phase = (float)(OutPadVisuals.Num() % 11) * 0.55f;
		V.BaseColor = FLinearColor(0.3f, 1.6f, 1.9f);
		V.RingColor = FLinearColor(0.3f, 2.0f, 2.4f);
		V.RingActor = Cylinder(World, FVector(S[0], S[1], 2.5f), PadSmallVisualRadius * 1.35f, 5, V.RingColor, 0.f, 0.25f, &V.RingMat);
		V.Actor = Cylinder(World, FVector(S[0], S[1], 11), PadSmallVisualRadius, 18, V.BaseColor, 0.f, 0.25f, &V.PadMat);
		OutPadVisuals.Add(V);
	}
}

void BFArena::SetPadVisible(const FBFPadVisual& Pad, bool Visible)
{
	if (Pad.Actor) Pad.Actor->SetActorHiddenInGame(!Visible);
	if (Pad.RingActor) Pad.RingActor->SetActorHiddenInGame(!Visible);
}

void BFArena::PulsePads(const TArray<FBFPadVisual>& Pads, float TimeSeconds)
{
	for (const FBFPadVisual& P : Pads)
	{
		if (!P.Actor || P.Actor->IsHidden()) continue;
		float Pulse = 0.9f + 0.1f * FMath::Sin(TimeSeconds * 2.5f + P.Phase);
		if (P.PadMat) P.PadMat->SetVectorParameterValue(TEXT("Color"), P.BaseColor * (0.85f + 0.3f * Pulse));
		if (P.RingMat) P.RingMat->SetVectorParameterValue(TEXT("Color"), P.RingColor * (0.9f + 0.2f * FMath::Sin(TimeSeconds * 3.0f + P.Phase)));
	}
}
