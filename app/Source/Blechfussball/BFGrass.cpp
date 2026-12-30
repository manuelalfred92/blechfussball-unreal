#include "BFGrass.h"
#include "BFConfig.h"
#include "BFGraphics.h"
#include "BFSettings.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

using namespace BFConfig;

namespace
{
	constexpr float PatchSize = 128.f;
	constexpr float BladeHeight = 6.5f;

	// Ein Rasenstueck: Halme auf gestoertem Raster, reproduzierbar.
	// UV0 = (Zufall je Halm, Hoehe 0..1), ausgewertet in M_BFGrass.
	FMeshDescription MakePatch(int32 PerSide, float Width, bool bTwoSegments)
	{
		FMeshDescription Desc;
		FStaticMeshAttributes Attr(Desc);
		Attr.Register();
		TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector2f> UV = Attr.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
		const FPolygonGroupID Group = Desc.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Gras");
		FRandomStream Rng(4711);
		const float Cell = PatchSize / PerSide;

		auto Vert = [&](const FVector3f& P, float Rand, float T)
		{
			const FVertexID V = Desc.CreateVertex();
			Pos[V] = P;
			const FVertexInstanceID I = Desc.CreateVertexInstance(V);
			UV.Set(I, 0, FVector2f(Rand, T));
			Nrm[I] = FVector3f(0.f, 0.f, 1.f);
			return I;
		};
		auto Tri = [&](FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C)
		{
			Desc.CreateTriangle(Group, { A, B, C });
		};

		for (int32 y = 0; y < PerSide; ++y)
		{
			for (int32 x = 0; x < PerSide; ++x)
			{
				const FVector3f Root(-PatchSize * 0.5f + (x + Rng.FRand()) * Cell, -PatchSize * 0.5f + (y + Rng.FRand()) * Cell, 0.f);
				const float A = Rng.FRand() * 2.f * PI;
				const FVector3f Side = FVector3f(FMath::Cos(A), FMath::Sin(A), 0.f) * (Width * 0.5f);
				const float B = Rng.FRand() * 2.f * PI;
				const float H = BladeHeight * Rng.FRandRange(0.65f, 1.f);
				const FVector3f Lean = FVector3f(FMath::Cos(B), FMath::Sin(B), 0.f) * (H * Rng.FRandRange(0.1f, 0.55f));
				const float Rand = Rng.FRand();
				const FVertexInstanceID L = Vert(Root - Side, Rand, 0.f);
				const FVertexInstanceID R = Vert(Root + Side, Rand, 0.f);
				const FVertexInstanceID Tip = Vert(Root + Lean + FVector3f(0.f, 0.f, H), Rand, H / BladeHeight);
				if (!bTwoSegments)
				{
					Tri(L, R, Tip);
					continue;
				}
				const FVector3f Mid = Root + Lean * 0.3f + FVector3f(0.f, 0.f, H * 0.58f);
				const FVertexInstanceID ML = Vert(Mid - Side * 0.75f, Rand, 0.58f * H / BladeHeight);
				const FVertexInstanceID MR = Vert(Mid + Side * 0.75f, Rand, 0.58f * H / BladeHeight);
				Tri(L, R, MR);
				Tri(L, MR, ML);
				Tri(ML, MR, Tip);
			}
		}
		return Desc;
	}

	UStaticMesh* MakePatchMesh(UObject* Outer, int32 Detail)
	{
		// Nah dicht und gebogen, weiter weg weniger, dafuer breitere Halme.
		// Detailstufe Mittel: weniger Halme je Stueck (68 % je Achse, etwa halbe Dichte).
		const int32 Percent = (Detail <= 1) ? 68 : 100;
		auto Sides = [Percent](int32 Side) { return FMath::Max(4, (Side * Percent + 50) / 100); };
		const FMeshDescription Lods[] = {
			MakePatch(Sides(56), 0.95f, true), MakePatch(Sides(34), 1.7f, false), MakePatch(Sides(17), 3.2f, false)
		};
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer);
		Mesh->bAllowCPUAccess = true;
		// Der dritte Parameter (ImportedMaterialSlotName) existiert nur mit Editor-Daten.
#if WITH_EDITORONLY_DATA
		FStaticMaterial Gras(nullptr, TEXT("Gras"), TEXT("Gras"));
#else
		FStaticMaterial Gras(nullptr, TEXT("Gras"));
#endif
		// UpdateUVChannelData ist Editor-only. Im ausgelieferten Build muss die Dichte
		// fuer das Textur-Streaming (T_Grass_Color) von Hand gesetzt werden, sonst
		// bleibt der Kanal leer (Ensure in GetUVChannelData, Streaming ohne Mass).
		// UV0 spannt sich ueber ein Stueck von PatchSize uu.
		Gras.UVChannelData = FMeshUVChannelInfo(PatchSize);
		Mesh->GetStaticMaterials().Add(Gras);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bFastBuild = true;
		Params.bBuildSimpleCollision = false;
		Params.bAllowCpuAccess = true;
		if (!Mesh->BuildFromMeshDescriptions({ &Lods[0], &Lods[1], &Lods[2] }, Params)) return nullptr;
		if (FStaticMeshRenderData* Data = Mesh->GetRenderData())
		{
			const float ScreenSizes[] = { 1.f, 0.10f, 0.045f };
			for (int32 i = 0; i < 3; ++i) Data->ScreenSize[i].Default = ScreenSizes[i];
		}
		return Mesh;
	}
}

void BFGrass::Build(UWorld* World)
{
	int32 Enabled = 1;
	FParse::Value(FCommandLine::Get(), TEXT("bf.Rasen="), Enabled);
	if (!World || Enabled == 0 || !FApp::CanEverRender()) return;
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFGrass"));
	if (!Material)
	{
		UE_LOG(LogTemp, Warning, TEXT("Rasen: M_BFGrass fehlt, keine Halme"));
		return;
	}
	// L2: Detailstufe aus den Einstellungen (0 = Niedrig: aus, 1 = Mittel, 2 = Hoch).
	// -autoshot (Visreg) sieht immer die volle Stufe, unabhaengig von der Datei.
	const bool bAutoShot = FParse::Param(FCommandLine::Get(), TEXT("autoshot"));
	const int32 Detail = bAutoShot ? BFGraphics::DefaultDetailLevel : BFGraphics::ClampDetail(G_BFSettings.DetailLevel);
	if (Detail <= 0)
	{
		UE_LOG(LogTemp, Log, TEXT("Rasen: aus (Detailstufe Niedrig)"));
		return;
	}
	AActor* Actor = World->SpawnActor<AActor>();
	if (!Actor) return;
	Actor->Tags.Add(TEXT("BFGrass"));
	UHierarchicalInstancedStaticMeshComponent* Grass = NewObject<UHierarchicalInstancedStaticMeshComponent>(Actor);
	UStaticMesh* Mesh = MakePatchMesh(Grass, Detail);
	if (!Mesh) { Actor->Destroy(); return; }
	Actor->SetRootComponent(Grass);
	Grass->SetStaticMesh(Mesh);
	Grass->SetMaterial(0, Material);
	Grass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Grass->SetCanEverAffectNavigation(false);
	Grass->SetCastShadow(false);
	// M_BFGrass laesst die Halme bis 3000 uu auf null schrumpfen.
	Grass->SetCullDistances(0, 3100);

	// Feld bis unter den Rampenansatz, dazu die beiden Torraeume. Die genaue
	// Form (Ecken, Linien, Pads) schneidet T_GrassHeight aus.
	TArray<FTransform> Patches;
	FRandomStream Rng(99);
	const float MaxX = FieldHalfLength + GoalDepth - 60.f;
	const int32 Nx = FMath::CeilToInt(MaxX / PatchSize), Ny = FMath::CeilToInt((FieldHalfWidth - 190.f) / PatchSize);
	for (int32 y = -Ny; y < Ny; ++y)
	{
		for (int32 x = -Nx; x < Nx; ++x)
		{
			const FVector P((x + 0.5f) * PatchSize, (y + 0.5f) * PatchSize, 0.f);
			if (FMath::Abs(P.X) > FieldHalfLength - 190.f + PatchSize * 0.5f && FMath::Abs(P.Y) > GoalHalfWidth) continue;
			if (FMath::Abs(P.X) + FMath::Abs(P.Y) > FieldHalfLength + FieldHalfWidth - CornerCut) continue;
			Patches.Add(FTransform(FRotator(0.f, 90.f * Rng.RandRange(0, 3), 0.f), P));
		}
	}
	Grass->AddInstances(Patches, false);
	Grass->RegisterComponent();
	UE_LOG(LogTemp, Log, TEXT("Rasen: Detailstufe %s, %d Stuecke, Dreiecke je Stueck %d/%d/%d"), *BFGraphics::DetailLabel(Detail), Patches.Num(),
		Mesh->GetNumTriangles(0), Mesh->GetNumTriangles(1), Mesh->GetNumTriangles(2));
}

void BFGrass::Rebuild(UWorld* World)
{
	if (!World) return;
	// Erst sammeln, dann zerstoeren (Iterator nicht waehrend des Aenderns nutzen).
	TArray<AActor*> Old;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BFGrass"))) Old.Add(*It);
	}
	for (AActor* A : Old)
	{
		if (IsValid(A)) A->Destroy();
	}
	Build(World);
}
