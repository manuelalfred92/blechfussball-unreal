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
#include "Engine/TextureCube.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameters.h"
#include "Engine/Texture2D.h"
#include "BFConfig.h"
#include "BFArenaGeometry.h"
#include "ProceduralMeshComponent.h"
#include "EngineUtils.h"
#include "UObject/StrongObjectPtr.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "BFGoalNetData.h"

using namespace BFConfig;

// G1b: Oberflaechen fuer M_BFBase (CC0-PBR: Color/Normal/Rough) und
// M_ArenaGlass (transparente Waende). Plain = Master-Defaults
// (T_White / T_FlatNormal / T_White), Roughness wie uebergeben.
// Grass -> T_Grass_*, Metal/Ceiling -> T_Metal_*, Wall/Concrete -> T_Concrete_*.
enum class EBFArenaSurface : uint8 { Plain, Grass, Metal, Wall, Ceiling, Concrete, Glass, Glow };

// G1-Nachtrag: statische Asset-Zeiger GC-sicher halten (TStrongObjectPtr).
// Vorher konnte GC das Material zwischen Laden und Paint() einsammeln
// (Absturz im NetTest-Host in UMaterialInstanceDynamic::Create).
static UMaterialInterface* GetArenaParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFBase")))
			Parent.Reset(Loaded);
	}
	return Parent.IsValid() ? Parent.Get() : UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
}

static UMaterialInterface* GetGlassParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_ArenaGlass")))
			Parent.Reset(Loaded);
	}
	return Parent.IsValid() ? Parent.Get() : UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
}

// G2: Himmel - HDRI-Cubemap (Poly Haven CC0, T_SkyHDRI) + Unlit-Sky-Material
// (M_BFSky: Cube-Sample in Blickrichtung, Parameter SkyCube/Intensity).
static UMaterialInterface* GetSkyParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFSky")))
			Parent.Reset(Loaded);
	}
	return Parent.IsValid() ? Parent.Get() : nullptr;
}

static UTextureCube* GetSkyCubemap()
{
	static TStrongObjectPtr<UTextureCube> Cube;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UTextureCube* Loaded = LoadObject<UTextureCube>(nullptr, TEXT("/Game/Arena/Textures/T_SkyHDRI")))
			Cube.Reset(Loaded);
	}
	return Cube.IsValid() ? Cube.Get() : nullptr;
}

// G3: Tornetz-Material (Masked, Maschen per OpacityMask procedural).
static UMaterialInterface* GetNetParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFNet")))
			Parent.Reset(Loaded);
	}
	return Parent.IsValid() ? Parent.Get() : nullptr;
}

struct FBFArenaSurfaceTextures
{
	TStrongObjectPtr<UTexture> Base;
	TStrongObjectPtr<UTexture> Normal;
	TStrongObjectPtr<UTexture> Rough;
};

static const FBFArenaSurfaceTextures* GetSurfaceTextures(EBFArenaSurface Surface)
{
	// Einmal laden: 3 PBR-Saetze (Grass, Metal, Concrete); Ceiling teilt
	// Metal, Wall teilt Concrete mit den Tribuehnen. Zaehlung 9/9 bezieht
	// sich auf die neun distincten PBR-Dateien.
	static FBFArenaSurfaceTextures Sets[3];
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		static const TCHAR* Paths[3][3] = {
			{ TEXT("/Game/Arena/Textures/T_Grass_Color"), TEXT("/Game/Arena/Textures/T_Grass_Normal"), TEXT("/Game/Arena/Textures/T_Grass_Rough") },
			{ TEXT("/Game/Arena/Textures/T_Metal_Color"), TEXT("/Game/Arena/Textures/T_Metal_Normal"), TEXT("/Game/Arena/Textures/T_Metal_Rough") },
			{ TEXT("/Game/Arena/Textures/T_Concrete_Color"), TEXT("/Game/Arena/Textures/T_Concrete_Normal"), TEXT("/Game/Arena/Textures/T_Concrete_Rough") },
		};
		int32 Loaded = 0;
		for (int32 s = 0; s < 3; ++s)
		{
			if (UTexture* Tex = LoadObject<UTexture>(nullptr, Paths[s][0])) { Sets[s].Base.Reset(Tex); ++Loaded; }
			if (UTexture* Tex = LoadObject<UTexture>(nullptr, Paths[s][1])) { Sets[s].Normal.Reset(Tex); ++Loaded; }
			if (UTexture* Tex = LoadObject<UTexture>(nullptr, Paths[s][2])) { Sets[s].Rough.Reset(Tex); ++Loaded; }
		}
		UE_LOG(LogTemp, Log, TEXT("G1b: Arena-Material M_BFBase geladen (PBR: %d/9, Glas: %d)"), Loaded, GetGlassParentMaterial() != UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface) ? 1 : 0);
	}
	switch (Surface)
	{
	case EBFArenaSurface::Grass: return &Sets[0];
	case EBFArenaSurface::Metal:
	case EBFArenaSurface::Ceiling: return &Sets[1];
	case EBFArenaSurface::Wall:
	case EBFArenaSurface::Concrete: return &Sets[2];
	default: return nullptr;
	}
}

// Tiling (Wiederholungen pro UV 0..1) aus den Box-Massen in uu ableiten:
// Gras ~350, Wand ~275, Metall ~175, Decke ~250 uu pro Kachel. Bei Flach-
// platten (z- klein) laufen U/V entlang X/Y; bei Waenden (eine horizontale
// Achse duenn) laeuft die zweite Achse entlang Z statt Y.
static FVector2D TilingForBox(const FVector& ScaleCm, EBFArenaSurface Surface)
{
	float TileSize = 0.f;
	switch (Surface)
	{
	case EBFArenaSurface::Grass: TileSize = 350.f; break;
	case EBFArenaSurface::Wall:
	case EBFArenaSurface::Concrete: TileSize = 275.f; break;
	case EBFArenaSurface::Metal: TileSize = 175.f; break;
	case EBFArenaSurface::Ceiling: TileSize = 250.f; break;
	default: return FVector2D(1.f, 1.f);
	}
	if (ScaleCm.Z <= FMath::Min(ScaleCm.X, ScaleCm.Y))
		return FVector2D(ScaleCm.X / TileSize, ScaleCm.Y / TileSize);
	if (FMath::Min(ScaleCm.X, ScaleCm.Y) < ScaleCm.Z)
		return FVector2D(FMath::Max(ScaleCm.X, ScaleCm.Y) / TileSize, ScaleCm.Z / TileSize);
	return FVector2D(FMath::Max(ScaleCm.X, ScaleCm.Y) / TileSize, ScaleCm.Z / TileSize);
}

static FVector2D TilingForCylinder(float Radius, float Height, EBFArenaSurface Surface)
{
	float TileSize = 0.f;
	switch (Surface)
	{
	case EBFArenaSurface::Grass: TileSize = 350.f; break;
	case EBFArenaSurface::Wall:
	case EBFArenaSurface::Concrete: TileSize = 275.f; break;
	case EBFArenaSurface::Metal: TileSize = 175.f; break;
	case EBFArenaSurface::Ceiling: TileSize = 250.f; break;
	default: return FVector2D(1.f, 1.f);
	}
	const float Diameter = Radius * 2.f;
	if (Height <= Diameter)
		return FVector2D(Diameter / TileSize, Diameter / TileSize);
	return FVector2D(Diameter / TileSize, Height / TileSize);
}

static UMaterialInstanceDynamic* Paint(UWorld* World, FLinearColor Col, float Rough = 0.85f, EBFArenaSurface Surface = EBFArenaSurface::Plain, const FVector2D& Tiling = FVector2D(1.f, 1.f))
{
	// G1b: M_BFBase (Color * Tex.RGB, NormalTex, Roughness * RoughTex.G,
	// UV = TexCoord * UVTiling) bzw. M_ArenaGlass fuer transparente Waende.
	// Fehlt ein Parent, greift das Engine-Default-Material; "Glow" entsteht
	// durch HDR-Farben (>1) plus Bloom (PostProcessVolume in Build()).
	if (Surface == EBFArenaSurface::Glass)
	{
		// G1c: echtes Glas - niedrige Grunddeckung, Fresnel im Material,
		// glatte Reflexion (Specular 1, Roughness 0.03).
		UMaterialInstanceDynamic* G = UMaterialInstanceDynamic::Create(GetGlassParentMaterial(), World);
		if (!G) return nullptr;
		G->SetVectorParameterValue(TEXT("Color"), Col);
		G->SetScalarParameterValue(TEXT("Opacity"), 0.05f);
		G->SetScalarParameterValue(TEXT("Roughness"), 0.03f);
		G->SetScalarParameterValue(TEXT("Specular"), 1.0f);
		return G;
	}
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(GetArenaParentMaterial(), World);
	if (!D) return nullptr;
	D->SetVectorParameterValue(TEXT("Color"), Col);
	if (Surface == EBFArenaSurface::Plain || Surface == EBFArenaSurface::Glow)
	{
		D->SetScalarParameterValue(TEXT("Roughness"), Rough);
		D->SetScalarParameterValue(TEXT("Specular"), Surface == EBFArenaSurface::Glow ? 0.15f : 0.5f);
		D->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
		D->SetScalarParameterValue(TEXT("EmissiveScale"), Surface == EBFArenaSurface::Glow ? 1.0f : 0.0f);
		return D;
	}
	// PBR (G1c): Gras matt (keine Rough-Textur, Specular 0.06), Beton matt,
	// Metall halb-metallisch (Metallic 0.35, Specular 0.8, Rough-Textur):
	// volles Metallic (1.0) wird ohne Reflexionsumgebung schwarz.
	D->SetScalarParameterValue(TEXT("Metallic"), (Surface == EBFArenaSurface::Metal || Surface == EBFArenaSurface::Ceiling) ? 0.30f : 0.0f);
	D->SetScalarParameterValue(TEXT("Specular"), Surface == EBFArenaSurface::Grass ? 0.06f : ((Surface == EBFArenaSurface::Metal || Surface == EBFArenaSurface::Ceiling) ? 0.9f : 0.3f));
	D->SetScalarParameterValue(TEXT("EmissiveScale"), 0.0f);
	D->SetScalarParameterValue(TEXT("Roughness"), Surface == EBFArenaSurface::Grass ? 0.96f : 1.0f);
	if (const FBFArenaSurfaceTextures* Set = GetSurfaceTextures(Surface))
	{
		if (Set->Base.IsValid()) D->SetTextureParameterValue(TEXT("Tex"), Set->Base.Get());
		if (Set->Normal.IsValid()) D->SetTextureParameterValue(TEXT("NormalTex"), Set->Normal.Get());
		// Gras bleibt matt: Rough-Textur nur fuer Metall/Beton.
		if (Surface != EBFArenaSurface::Grass && Set->Rough.IsValid()) D->SetTextureParameterValue(TEXT("RoughTex"), Set->Rough.Get());
	}
	D->SetVectorParameterValue(TEXT("UVTiling"), FLinearColor(Tiling.X, Tiling.Y, 0.f, 0.f));
	return D;
}

static AActor* Box(UWorld* World, const FVector& Loc, const FVector& ScaleCm, FLinearColor Col, float YawDeg = 0.f, float PitchDeg = 0.f, float RollDeg = 0.f, float Rough = 0.85f, UMaterialInstanceDynamic** OutMat = nullptr, EBFArenaSurface Surface = EBFArenaSurface::Plain)
{
	static int32 Seq = 0;
	FActorSpawnParameters SP;
	SP.Name = *FString::Printf(TEXT("BFBox%02d"), ++Seq);
	FTransform Xf(FRotator(PitchDeg, YawDeg, RollDeg), Loc, FVector::OneVector);
	// WICHTIG: AStaticMeshActor statt nacktem AActor â€” nur so traegt die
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
	const FVector2D Tiling = TilingForBox(ScaleCm, Surface);
	if (OutMat) *OutMat = Paint(World, Col, Rough, Surface, Tiling);
	M->SetMaterial(0, OutMat && *OutMat ? *OutMat : Paint(World, Col, Rough, Surface, Tiling));
	return A;
}

static AActor* Cylinder(UWorld* World, const FVector& Loc, float Radius, float Height, FLinearColor Col, float YawDeg = 0.f, float Rough = 0.4f, UMaterialInstanceDynamic** OutMat = nullptr, EBFArenaSurface Surface = EBFArenaSurface::Plain)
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
	const FVector2D Tiling = TilingForCylinder(Radius, Height, Surface);
	if (OutMat) *OutMat = Paint(World, Col, Rough, Surface, Tiling);
	M->SetMaterial(0, OutMat && *OutMat ? *OutMat : Paint(World, Col, Rough, Surface, Tiling));
	return A;
}

// G3: Tornetz - OBJ aus tools/art/gen_goal_net.py (v/vt 1:1, Dreiecke), als
// Prozedural-Mesh mit UVs; M_BFNet erzeugt die feinen Maschen per OpacityMask.
// Eingebettete Fallback-Kopie BFGoalNetData.h (gen_goal_net_embedded.ps1).
struct FBFGoalNetMesh
{
	TArray<FVector> Verts;
	TArray<FVector2D> UVs;
	TArray<FVector> Normals;
	TArray<int32> Indices;
};

static bool LoadGoalNetObjText(FString& OutText, FString& OutSource)
{
	const FString ExecDir = FPaths::GetPath(FPlatformProcess::ExecutablePath());
	const TArray<FString> Candidates = {
		FPaths::ProjectDir() / TEXT("tools/art/out/bf_goal_net.obj"),
		FPaths::ProjectContentDir() / TEXT("Art/bf_goal_net.obj"),
		ExecDir / TEXT("bf_goal_net.obj"),
	};
	for (const FString& Path : Candidates)
	{
		if (IFileManager::Get().FileExists(*Path) && FFileHelper::LoadFileToString(OutText, *Path))
		{
			OutSource = Path;
			return true;
		}
	}
	OutText = BFGoalNetObjText();
	OutSource = TEXT("<eingebettet: BFGoalNetData.h>");
	return !OutText.IsEmpty();
}

static bool ParseGoalNetObj(const FString& Text, FBFGoalNetMesh& Out)
{
	Out = FBFGoalNetMesh();
	TArray<FVector> AllV;
	TArray<FVector2D> AllVT;
	TArray<FString> Lines;
	Text.ParseIntoArray(Lines, TEXT("\n"), false);
	for (const FString& RawLine : Lines)
	{
		FString Line = RawLine.TrimStartAndEnd();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
		TArray<FString> Tok;
		Line.ParseIntoArrayWS(Tok, nullptr, true);
		if (Tok.Num() < 2) continue;
		if (Tok[0] == TEXT("v") && Tok.Num() >= 4)
			AllV.Add(FVector(FCString::Atod(*Tok[1]), FCString::Atod(*Tok[2]), FCString::Atod(*Tok[3])));
		else if (Tok[0] == TEXT("vt") && Tok.Num() >= 3)
			AllVT.Add(FVector2D(FCString::Atod(*Tok[1]), FCString::Atod(*Tok[2])));
		else if (Tok[0] == TEXT("f") && Tok.Num() >= 4)
		{
			// Generator schreibt "f a/a b/b c/c" (v-Index == vt-Index).
			TArray<int32> Corner;
			for (int32 i = 1; i < Tok.Num(); ++i)
			{
				const int32 Slash = Tok[i].Find(TEXT("/"), ESearchCase::IgnoreCase);
				const FString Head = Slash >= 0 ? Tok[i].Left(Slash) : Tok[i];
				const int32 Idx = FCString::Atoi(*Head) - 1;
				if (Idx >= 0 && Idx < AllV.Num()) Corner.Add(Idx);
			}
			for (int32 i = 1; i + 1 < Corner.Num(); ++i)
			{
				Out.Indices.Add(Corner[0]);
				Out.Indices.Add(Corner[i]);
				Out.Indices.Add(Corner[i + 1]);
			}
		}
	}
	if (AllV.Num() == 0 || Out.Indices.Num() < 3) return false;
	Out.Verts = AllV;
	Out.UVs.SetNum(AllV.Num());
	for (int32 i = 0; i < AllV.Num(); ++i)
		Out.UVs[i] = i < AllVT.Num() ? AllVT[i] : FVector2D::ZeroVector;
	// Flaechennormale je Vertex (Lit-Material; die Maske ist TwoSided).
	Out.Normals.SetNumZeroed(AllV.Num());
	for (int32 i = 0; i + 2 < Out.Indices.Num(); i += 3)
	{
		const FVector& A = Out.Verts[Out.Indices[i]];
		const FVector& B = Out.Verts[Out.Indices[i + 1]];
		const FVector& C = Out.Verts[Out.Indices[i + 2]];
		const FVector N = (B - A).Cross(C - A);
		Out.Normals[Out.Indices[i]] += N;
		Out.Normals[Out.Indices[i + 1]] += N;
		Out.Normals[Out.Indices[i + 2]] += N;
	}
	for (FVector& N : Out.Normals) N = N.SizeSquared() > 0.f ? N.GetSafeNormal() : FVector(0, 0, 1);
	return true;
}

// Erzeugt den Tornetz-Actor fuer ein Tor (Side +1 = +X-Tor, -1 = -X-Tor,
// um 180 Grad gedreht). Lokale Mesh-Koordinaten: Torlinienmitte am Boden,
// +X ins Tor. NoCollision, CastShadow aus (nur Optik).
static bool CreateGoalNetActor(UWorld* World, float Side, UMaterialInterface* NetMaterial)
{
	FString Text, Source;
	FBFGoalNetMesh Net;
	if (!LoadGoalNetObjText(Text, Source) || !ParseGoalNetObj(Text, Net))
	{
		UE_LOG(LogTemp, Warning, TEXT("G3: Tornetz-OBJ nicht ladbar/ungueltig"));
		return false;
	}
	const FString Name = Side > 0.f ? TEXT("BFArenaGoalNetMeshP") : TEXT("BFArenaGoalNetMeshM");
	FActorSpawnParameters SP;
	SP.Name = FName(*Name);
	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
	if (!Actor) return false;
	UProceduralMeshComponent* PMC = NewObject<UProceduralMeshComponent>(Actor, *Name);
	Actor->SetRootComponent(PMC);
	Actor->AddOwnedComponent(PMC);
	PMC->RegisterComponent();
	PMC->SetMobility(EComponentMobility::Movable);
	PMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PMC->CastShadow = false;
	PMC->CreateMeshSection(0, Net.Verts, Net.Indices, Net.Normals, Net.UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	if (NetMaterial) PMC->SetMaterial(0, NetMaterial);
	const FVector Loc(Side * FieldHalfLength, 0.f, 0.f);
	const FRotator Rot(0.f, Side > 0.f ? 0.f : 180.f, 0.f);
	Actor->SetActorLocationAndRotation(Loc, Rot);
	UE_LOG(LogTemp, Log, TEXT("G3: Tornetz %s geladen aus %s: %d Dreiecke, %d Punkte"), *Name, *Source, Net.Indices.Num() / 3, Net.Verts.Num());
	return true;
}

// P9: eine Rampenflaeche (FloorWallRamps bzw. WallCeilingRamps aus
// BFArenaGeometry::Build()) als Prozedural-Mesh. Nur Optik: NoCollision,
// keine Physik. Normale/UV aus den Dreiecken wie bisher.
static void CreateArenaRampMesh(UWorld* World, const BFArenaGeometry::FBFMesh& Ramp, const FString& ActorName, FLinearColor Col, float Rough, EBFArenaSurface Surface = EBFArenaSurface::Plain, const FVector2D& Tiling = FVector2D(1.f, 1.f))
{
	if (!World || Ramp.IsEmpty()) return;
	TArray<FVector> Normals;
	Normals.SetNumZeroed(Ramp.Vertices.Num());
	for (int32 i = 0; i + 2 < Ramp.Indices.Num(); i += 3)
	{
		const FVector& A = Ramp.Vertices[Ramp.Indices[i]];
		const FVector& B = Ramp.Vertices[Ramp.Indices[i + 1]];
		const FVector& C = Ramp.Vertices[Ramp.Indices[i + 2]];
		const FVector N = (B - A).Cross(C - A).GetSafeNormal();
		Normals[Ramp.Indices[i]] += N;
		Normals[Ramp.Indices[i + 1]] += N;
		Normals[Ramp.Indices[i + 2]] += N;
	}
	for (FVector& N : Normals) N = N.SizeSquared() > 0.f ? N.GetSafeNormal() : FVector(0, 0, 1);
	TArray<FVector2D> UVs;
	UVs.SetNum(Ramp.Vertices.Num());
	for (int32 i = 0; i < Ramp.Vertices.Num(); ++i) UVs[i] = FVector2D(Ramp.Vertices[i].X / 100.f, Ramp.Vertices[i].Y / 100.f);
	FActorSpawnParameters SP;
	SP.Name = FName(*ActorName);
	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
	if (!Actor) return;
	UProceduralMeshComponent* PMC = NewObject<UProceduralMeshComponent>(Actor, *ActorName);
	Actor->AddOwnedComponent(PMC);
	PMC->RegisterComponent();
	PMC->SetMobility(EComponentMobility::Movable);
	PMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PMC->CastShadow = false;
	// P9-Feedback 8: BFArenaGeometry windet die Dreiecke so, dass die
	// algebraische Normale zum Innenraum zeigt (fuer Kollision/Export).
	// UE rendert aber die im Uhrzeigersinn gesehene Seite als Frontface;
	// mit der Original-Windung liegt die Frontflaeche aussen und die Rampe
	// ist von innen backface-culled (unsichtbar). Daher Indizes fuer das
	// Rendering tauschen (B<->C); die Normale bleibt nach innen (Licht).
	TArray<int32> RenderIndices;
	RenderIndices.Reserve(Ramp.Indices.Num());
	for (int32 i = 0; i + 2 < Ramp.Indices.Num(); i += 3)
	{
		RenderIndices.Add(Ramp.Indices[i]);
		RenderIndices.Add(Ramp.Indices[i + 2]);
		RenderIndices.Add(Ramp.Indices[i + 1]);
	}
	PMC->CreateMeshSection(0, Ramp.Vertices, RenderIndices, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	PMC->SetMaterial(0, Paint(World, Col, Rough, Surface, Tiling));
}

void BFArena::Build(UWorld* World, TArray<FBFPadVisual>& OutPadVisuals)
{
	if (!World) return;
	// G1b: farbige PBR-Texturen -> nur neutrale Tints (kein Graustufen-Look).
	// G2: Grass005 (ambientCG CC0) ist bereits saftig-gruen; Tints nur noch
	// leicht aufhellen (vorher 1,35/1,38/1,25 fuer das dunkle Grass002).
	const FLinearColor GrassBase(1.06f, 1.08f, 0.98f);    // Hauptrasen
	const FLinearColor GrassStripe(1.24f, 1.24f, 1.12f);  // Mahdstreifen leicht heller
	const FLinearColor WallCol(0.85f, 0.88f, 0.90f);      // Beton-Wandpaneele
	const FLinearColor WallDark(0.72f, 0.82f, 0.92f);     // dunkle Pfosten (G2: Metal038 ist dunkler)
	const FLinearColor GlassCol(0.58f, 0.74f, 0.84f);     // Glaswaende
	const FLinearColor CeilCol(1.95f, 2.00f, 2.10f);    // helles Stahl-Dach (G2: Metal038 dunkler)
	// G1b: untere Wand solide bis 460 uu, oberhalb Glas (nur Sichtgeometrie;
	// Kollision/Physik bleiben in BFArenaGeometry unveraendert).
	const float WallSolidTop = 460.f;
	const float GlassH = FieldHeight - WallSolidTop;
	const float GlassZ = WallSolidTop + GlassH * 0.5f;
	const FLinearColor BlueCol(0.10f, 0.45f, 1.0f);
	const FLinearColor OrangeCol(1.0f, 0.55f, 0.08f);
	const FLinearColor WhiteCol(0.95f, 0.95f, 0.95f);
	const FLinearColor GoldCol(1.8f, 1.3f, 0.28f);       // HDR: leuchtende Goldkante
	const FLinearColor FrameCol(1.75f, 1.80f, 1.88f);     // heller Stahl-Torrahmen (G2)
	const FLinearColor NetCol(0.16f, 0.18f, 0.22f);
	const FLinearColor SkyCol(0.20f, 2.05f, 2.70f);       // HDR-Tuerkis: niedriger Rotanteil haelt die Farbe nach dem Tonemapping saettigt

	// --- Boden: Rasen mit Mahdstreifen (zwei Gruentoeone) ---
	Box(World, FVector(0, 0, -25), FVector(FieldHalfLength * 2 + 400, FieldHalfWidth * 2 + 400, 50), GrassBase, 0.f, 0.f, 0.f, 0.95f, nullptr, EBFArenaSurface::Grass);
	// P9-Feedback 11: Rasenboden bis zur Torrueckwand (X = +-6900, P11-6) - die
	// Hauptplatte endete bei +-5320, dahinter lag der Torraum ohne Sichtboden.
	for (float Side : {-1.f, 1.f})
	{
		const float X0 = FieldHalfLength + 200.f;
		const float X1 = FieldHalfLength + GoalDepth;
		Box(World, FVector(Side * (X0 + X1) * 0.5f, 0, -25), FVector(X1 - X0, GoalHalfWidth * 2 + 100, 50), GrassBase, 0.f, 0.f, 0.f, 0.95f, nullptr, EBFArenaSurface::Grass);
	}
	// P11-6: Streifenabstand 1024*1,15 = 1177,6 (10 Streifen ueber die neue Laenge).
	for (int32 i = 0; i < 10; ++i)
	{
		if (i % 2 == 0)
		{
			float Cx = -FieldHalfLength + 512.f * ArenaHorizontalScale + i * 1024.f * ArenaHorizontalScale;
			Box(World, FVector(Cx, 0, 2.f), FVector(1024.f * ArenaHorizontalScale, FieldHalfWidth * 2, 4), GrassStripe, 0.f, 0.f, 0.f, 0.95f, nullptr, EBFArenaSurface::Grass);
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
	Cylinder(World, FVector(0, 0, 4.f), 1170.f, 4.f, GrassStripe, 0.f, 0.95f, nullptr, EBFArenaSurface::Grass);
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
	// P9-Feedback 10: Seitenwand nur bis zur Bogen-Tangenz X (FieldHalfLength -
	// CornerRadius = 4563,2, P11-6), nicht mehr bis FieldHalfLength - sonst
	// stecken die Panels hinter dem Bogen. 8 Panels a SideTangencyX*2/8.
	const float SideTangencyX = FieldHalfLength - BFConfig::CornerRadius;
	const float PanelW = SideTangencyX * 2.f / 8.f;
	for (float Side : {-1.f, 1.f})
	{
		for (int32 i = 0; i < 8; ++i)
		{
			float Cx = -SideTangencyX + PanelW * 0.5f + i * PanelW;
			// G1b: solid 0..460, Glas 460..FieldHeight (gleiche Dicke/Position).
			Box(World, FVector(Cx, Side * (FieldHalfWidth + 25), WallSolidTop * 0.5f), FVector(PanelW, 50, WallSolidTop), WallCol, 0.f, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Wall);
			Box(World, FVector(Cx, Side * (FieldHalfWidth + 25), GlassZ), FVector(PanelW, 50, GlassH), GlassCol, 0.f, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
			Box(World, FVector(Cx, Side * (FieldHalfWidth + 46), 420.f), FVector(PanelW, 60, 90), i % 2 == 0 ? BlueCol : OrangeCol, 0.f, 0.f, 0.f, 0.4f);
			if (i > 0)
				// Dunkler Pfosten voller Hoehe (rahmt das Glas).
				Box(World, FVector(Cx - PanelW * 0.5f, Side * (FieldHalfWidth + 46), FieldHeight * 0.5f), FVector(18, 60, FieldHeight), WallDark, 0.f, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Metal);
		}
		Box(World, FVector(0, Side * (FieldHalfWidth + 46), FieldHeight - 35.f), FVector(SideTangencyX * 2, 70, 70), GoldCol, 0.f, 0.f, 0.f, 0.35f, nullptr, EBFArenaSurface::Metal);
	}
	// Runde Ecken + Goldkante: Bogen aus CornerSegments kleinen Wandsegmenten
	// (gleiche Quelle wie BFArenaGeometry::Build). Je Segment: Mitte auf dem
	// Bogen P(Theta) = C + R*(cos, sin) am Segmentmittelpunkt, um die halbe
	// Dicke (25) radial nach aussen versetzt, damit die Innenflaeche auf
	// dem Bogen liegt; Laenge = Bogenlaenge R*dTheta + kleiner Ueberlapp,
	// Yaw = Theta - 90 Grad (Tangente, Weltwinkel des radialen Vektors).
	// Theta laeuft je Ecke von 90 Grad bis 0 Grad (im lokalen, um SX/SY
	// gespiegelten System); der Weltwinkel ergibt sich aus dem radialen
	// Vektor (SX*cos, SY*sin).
	{
		const float R = BFConfig::CornerRadius;
		const int32 N = BFArenaGeometry::CornerSegments;
		const float StepRad = (UE_PI / 2.f) / (float)N;
		const float SegLen = R * StepRad + 20.f;
		for (float SX : {-1.f, 1.f}) for (float SY : {-1.f, 1.f})
		{
			const FVector2D Center(SX * (FieldHalfLength - R), SY * (FieldHalfWidth - R));
			for (int32 i = 0; i < N; ++i)
			{
				const float ThLocal = UE_HALF_PI - ((float)i + 0.5f) * StepRad; // Segmentmittelpunkt
				const FVector2D RadialLocal(FMath::Cos(ThLocal), FMath::Sin(ThLocal));
				const FVector2D Radial(SX * RadialLocal.X, SY * RadialLocal.Y);
				const FVector2D P = Center + Radial * R;
				const FVector Mid(P.X + Radial.X * 25.f, P.Y + Radial.Y * 25.f, WallSolidTop * 0.5f);
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Radial.Y, Radial.X)) - 90.f;
				Box(World, Mid, FVector(SegLen, 50, WallSolidTop), WallCol, Yaw, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Wall);
				Box(World, FVector(Mid.X, Mid.Y, GlassZ), FVector(SegLen, 50, GlassH), GlassCol, Yaw, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
				Box(World, FVector(Mid.X, Mid.Y, FieldHeight - 35.f), FVector(SegLen, 70, 70), GoldCol, Yaw, 0.f, 0.f, 0.35f, nullptr, EBFArenaSurface::Metal);
			}
		}
	}
	// Stirnwaende mit Toroeffnung + Akzentstreifen + Goldkante
	for (float Side : {-1.f, 1.f})
	{
		FLinearColor TeamCol = Side > 0 ? OrangeCol : BlueCol;
		// P9-Feedback 10/11: Stirnwand nur bis zur Bogen-Tangenz an der
		// Stirnwand (CornerY = FieldHalfWidth - CornerRadius = 3385,6, P11-6), nicht
		// bis FieldHalfWidth. Feedback 11: hier stand faelschlich
		// FieldHalfLength - CornerRadius, die Sicht-Stirnwand war damit zu lang.
		float CornerY = FieldHalfWidth - BFConfig::CornerRadius;
		float SegW = CornerY - GoalHalfWidth;
		for (float SZ : {-1.f, 1.f})
		{
			// G1b: solid 0..460, Glas 460..FieldHeight (gleiche Dicke/Position).
			Box(World, FVector(Side * (FieldHalfLength + 25), SZ * (GoalHalfWidth + SegW * 0.5f), WallSolidTop * 0.5f), FVector(50, SegW, WallSolidTop), WallCol, 0.f, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Wall);
			Box(World, FVector(Side * (FieldHalfLength + 25), SZ * (GoalHalfWidth + SegW * 0.5f), GlassZ), FVector(50, SegW, GlassH), GlassCol, 0.f, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
			Box(World, FVector(Side * (FieldHalfLength + 46), SZ * (GoalHalfWidth + SegW * 0.5f), 420.f), FVector(60, SegW, 90), TeamCol, 0.f, 0.f, 0.f, 0.4f);
		}
		// Ueber der Toroeffnung (GoalHeight > 460): vollstaendig Glas.
		Box(World, FVector(Side * (FieldHalfLength + 25), 0, GoalHeight + (FieldHeight - GoalHeight) * 0.5f), FVector(50, GoalHalfWidth * 2, FieldHeight - GoalHeight), GlassCol, 0.f, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
		Box(World, FVector(Side * (FieldHalfLength + 46), 0, FieldHeight - 35.f), FVector(60, GoalHalfWidth * 2, 70), GoldCol, 0.f, 0.f, 0.f, 0.35f, nullptr, EBFArenaSurface::Metal);
		// Torraum (Teamfarbe, etwas gedimmt)
		FLinearColor GoalCol = Side > 0 ? FLinearColor(0.85f, 0.45f, 0.08f) : FLinearColor(0.10f, 0.40f, 0.95f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth + 25), 0, GoalHeight * 0.5f), FVector(50, GoalHalfWidth * 2 + 100, GoalHeight), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth * 0.5f), -(GoalHalfWidth + 25), GoalHeight * 0.5f), FVector(GoalDepth, 50, GoalHeight), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth * 0.5f), GoalHalfWidth + 25, GoalHeight * 0.5f), FVector(GoalDepth, 50, GoalHeight), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		Box(World, FVector(Side * (FieldHalfLength + GoalDepth * 0.5f), 0, GoalHeight + 25), FVector(GoalDepth, GoalHalfWidth * 2, 50), GoalCol, 0.f, 0.f, 0.f, 0.5f);
		// Heller Torrahmen
		Box(World, FVector(Side * (FieldHalfLength + 10), -GoalHalfWidth, GoalHeight * 0.5f), FVector(60, 60, GoalHeight), FrameCol, 0.f, 0.f, 0.f, 0.3f, nullptr, EBFArenaSurface::Metal);
		Box(World, FVector(Side * (FieldHalfLength + 10), GoalHalfWidth, GoalHeight * 0.5f), FVector(60, 60, GoalHeight), FrameCol, 0.f, 0.f, 0.f, 0.3f, nullptr, EBFArenaSurface::Metal);
		Box(World, FVector(Side * (FieldHalfLength + 10), 0, GoalHeight + 30), FVector(60, GoalHalfWidth * 2 + 60, 60), FrameCol, 0.f, 0.f, 0.f, 0.3f, nullptr, EBFArenaSurface::Metal);
		// G3: feines Tornetz (bf_goal_net.obj aus tools/art/gen_goal_net.py,
		// Masken-Material M_BFNet) - der Actor entsteht weiter unten nach dem
		// Aufraeumen (BFArenaGoalNetMesh*). Nur falls das Material fehlt,
		// bleiben die alten Balken-Netzlinien als Fallback.
		if (!GetNetParentMaterial())
		{
			float Nx = Side * (FieldHalfLength + GoalDepth - 15.f);
			for (float Ny = -GoalHalfWidth + 180.f; Ny < GoalHalfWidth; Ny += 180.f)
				Box(World, FVector(Nx, Ny, GoalHeight * 0.5f), FVector(12, 12, GoalHeight), NetCol, 0.f, 0.f, 0.f, 0.7f);
			for (float Nz = 160.f; Nz < GoalHeight; Nz += 160.f)
				Box(World, FVector(Nx, 0, Nz), FVector(12, GoalHalfWidth * 2, 12), NetCol, 0.f, 0.f, 0.f, 0.7f);
			for (float Tx = Side * (FieldHalfLength + 220.f); Tx < Side * (FieldHalfLength + GoalDepth - 100.f); Tx += Side * 220.f)
				Box(World, FVector(Tx, 0, GoalHeight - 15.f), FVector(12, GoalHalfWidth * 2, 12), NetCol, 0.f, 0.f, 0.f, 0.7f);
		}
	}

	// --- Himmel + offenes Dach aus hellen Traegern (Licht + Himmel sichtbar) ---
	// G2: HDRI-Himmel (T_SkyHDRI, Poly Haven CC0) auf der Himmelsflaeche.
	// M_BFSky tastet die Cube-Map in Blickrichtung ab; ohne HDRI/Material
	// bleibt die bisherige HDR-Tuerkis-Flaeche (SkyCol) als Fallback.
	AActor* SkyBox = Box(World, FVector(0, 0, 3400.f), FVector(120000, 120000, 40), SkyCol, 0.f, 0.f, 0.f, 1.0f);
	UTextureCube* SkyCube = GetSkyCubemap();
	UMaterialInterface* SkyParent = GetSkyParentMaterial();
	bool bSkyHDRI = false;
	if (SkyBox && SkyCube && SkyParent)
	{
		if (UStaticMeshComponent* SkyMesh = SkyBox->FindComponentByClass<UStaticMeshComponent>())
		{
			if (UMaterialInstanceDynamic* SkyMID = UMaterialInstanceDynamic::Create(SkyParent, World))
			{
				SkyMID->SetTextureParameterValue(TEXT("SkyCube"), SkyCube);
				SkyMID->SetScalarParameterValue(TEXT("Intensity"), 1.12f);
				SkyMesh->SetMaterial(0, SkyMID);
				bSkyHDRI = true;
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("G2: Himmel %s (T_SkyHDRI %s, M_BFSky %s)"), bSkyHDRI ? TEXT("HDRI") : TEXT("Tuerkis-Fallback"),
		SkyCube ? TEXT("da") : TEXT("fehlt"), SkyParent ? TEXT("da") : TEXT("fehlt"));
	// P11-6: DachtrÃ¤ger auf die neuen ArenahÃ¤lften (FÃ¼nftel-AbstÃ¤nde).
	for (float Y : {-FieldHalfWidth, -FieldHalfWidth * 0.5f, 0.f, FieldHalfWidth * 0.5f, FieldHalfWidth})
		Box(World, FVector(0, Y, FieldHeight + 30.f), FVector(FieldHalfLength * 2 + 400, 260, 120), CeilCol, 0.f, 0.f, 0.f, 0.6f, nullptr, EBFArenaSurface::Ceiling);
	for (float X : {-FieldHalfLength, -FieldHalfLength * 0.5f, 0.f, FieldHalfLength * 0.5f, FieldHalfLength})
		Box(World, FVector(X, 0, FieldHeight + 90.f), FVector(260, FieldHalfWidth * 2 + 400, 120), CeilCol, 0.f, 0.f, 0.f, 0.6f, nullptr, EBFArenaSurface::Ceiling);

	// --- Tribuehnen (3 Stufen je Seite) + bunte Zuschauerpunkte ---
	const FLinearColor StandCol(0.85f, 0.88f, 0.90f);     // Beton-PBR, helle Tönung
	const FLinearColor StandCol2(0.95f, 0.97f, 0.99f);
	const FLinearColor DotCols[] = {
		FLinearColor(0.9f, 0.3f, 0.25f), FLinearColor(0.25f, 0.5f, 0.95f), FLinearColor(0.95f, 0.85f, 0.3f),
		FLinearColor(0.95f, 0.95f, 0.95f), FLinearColor(0.2f, 0.85f, 0.8f), FLinearColor(0.55f, 0.3f, 0.85f),
		FLinearColor(0.95f, 0.55f, 0.2f), FLinearColor(0.35f, 0.8f, 0.4f) };
	uint32 Rng = 12345u;
	auto NextDot = [&]() { Rng = Rng * 1664525u + 1013904223u; return DotCols[(Rng >> 16) % UE_ARRAY_COUNT(DotCols)]; };
	for (int32 Tier = 0; Tier < 4; ++Tier)
	{
		// G1b: Tribuehnen hinter der Glaswand sichtbar (Stufen ab ~420 uu
		// statt ueber dem Dach), nach aussen ansteigend.
		float Zc = 420.f + Tier * 360.f;
		float Top = Zc + 130.f;
		for (float S : {-1.f, 1.f})
		{
			// G1b: Tribuehnen als Beton-PBR (Surface Concrete), Sitzbloecke
			// in Team-/Neutralfarben auf den Stufen (Plain, keine Kollision).
			const float YPos = S * (FieldHalfWidth + 700.f + Tier * 650.f);
			const float XPos = S * (FieldHalfLength + 700.f + Tier * 650.f);
			Box(World, FVector(0, YPos, Zc), FVector(FieldHalfLength * 2 + 1200, 500, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete);
			int32 SegIdx = 0;
			for (float Cx = -FieldHalfLength - 400.f + 550.f; Cx <= FieldHalfLength + 400.f; Cx += 1200.f, ++SegIdx)
			{
				const FLinearColor BlockCol = (SegIdx + Tier) % 3 == 0 ? BlueCol : ((SegIdx + Tier) % 3 == 1 ? OrangeCol : FLinearColor(0.70f, 0.72f, 0.75f));
				Box(World, FVector(Cx, YPos, Top + 18.f), FVector(1100, 260, 36), BlockCol, 0.f, 0.f, 0.f, 0.85f);
			}
			for (float X = -FieldHalfLength - 400.f; X <= FieldHalfLength + 400.f; X += 340.f)
				Box(World, FVector(X, YPos, Top + 20.f), FVector(90, 90, 40), NextDot(), 0.f, 0.f, 0.f, 0.8f);
			Box(World, FVector(XPos, 0, Zc), FVector(500, FieldHalfWidth * 2 + 1200, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete);
			SegIdx = 0;
			for (float Cy = -FieldHalfWidth - 400.f + 550.f; Cy <= FieldHalfWidth + 400.f; Cy += 1200.f, ++SegIdx)
			{
				const FLinearColor BlockCol = (SegIdx + Tier) % 3 == 0 ? BlueCol : ((SegIdx + Tier) % 3 == 1 ? OrangeCol : FLinearColor(0.70f, 0.72f, 0.75f));
				Box(World, FVector(XPos, Cy, Top + 18.f), FVector(260, 1100, 36), BlockCol, 0.f, 0.f, 0.f, 0.85f);
			}
			for (float Y = -FieldHalfWidth - 400.f; Y <= FieldHalfWidth + 400.f; Y += 340.f)
				Box(World, FVector(XPos, Y, Top + 20.f), FVector(90, 90, 40), NextDot(), 0.f, 0.f, 0.f, 0.8f);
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
		// G2: einziger Forward-Prioritaets-Sun; die Fuell-Suns bleiben auf 0.
		// Vorher teilten sich vier Directional Lights die hoechste Prioritaet
		// -> gelbe Engine-Warnung "Multiple directional lights are competing".
		C->SetForwardShadingPriority(1);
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
		C->SetForwardShadingPriority(0);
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
			C->SetForwardShadingPriority(0);
		}
	}
	ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform(FRotator(0, 0, 0), FVector(0, 0, 4000), FVector::OneVector));
	if (Sky) if (auto* C = Sky->GetComponentByClass<USkyLightComponent>())
	{
		C->Mobility = EComponentMobility::Movable;
		if (SkyCube)
		{
			// G2: HDRI-Cubemap als Umgebungslicht UND Reflexionsumgebung
			// (Metall/Glas spiegeln den Himmel); untere Halbkugel = dunkles
			// Rasen-/Tribuenen-Streulicht statt Schwarz.
			C->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;
			C->bLowerHemisphereIsBlack = true;
			C->LowerHemisphereColor = FLinearColor(0.20f, 0.26f, 0.16f);
			C->SetCubemap(SkyCube);
			C->SetIntensity(1.25f);
			C->SetLightColor(FLinearColor(1.0f, 1.0f, 1.0f));
			C->RecaptureSky();
		}
		else
		{
			C->SetIntensity(1.60f); // staerker: horizontalen Flaechen (Himmel/Dach/Tribuehnen) fehlt Sonnenlicht
			C->SetLightColor(FLinearColor(0.85f, 0.95f, 1.0f));
		}
	}
	// Unter der Decke (Z=2044), sonst beleuchten sie nur das Dach.
	// P11-6: Punktlichter mit der Arena horizontal skaliert (5175 / 4025).
	for (auto& P : {FVector(-4500.f * ArenaHorizontalScale, -3500.f * ArenaHorizontalScale, 1700), FVector(4500.f * ArenaHorizontalScale, -3500.f * ArenaHorizontalScale, 1700), FVector(-4500.f * ArenaHorizontalScale, 3500.f * ArenaHorizontalScale, 1700), FVector(4500.f * ArenaHorizontalScale, 3500.f * ArenaHorizontalScale, 1700)})
	{
		APointLight* L = World->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(FRotator(0, 0, 0), P, FVector::OneVector));
		if (L) if (auto* C = L->GetComponentByClass<UPointLightComponent>())
		{
			C->Mobility = EComponentMobility::Movable; // sonst ohne Lightmap-Bake unsichtbar
			// G2: Stadion-Flutlicht - kuehleres Weiss, etwas staerker/weiter.
			C->SetIntensity(10000.f);
			C->SetAttenuationRadius(6500.f);
			C->SetLightColor(FLinearColor(0.93f, 0.96f, 1.0f));
		}
	}
	// G3: sichtbare Flutlicht-Baenke ueber den vier Punktlichtern (reine Optik,
	// NoCollision): dunkles Metallgehaeuse + 6 leuchtende Lampenfelder (HDR-
	// Weiss, Bloom) zur Feldmitte geneigt, unterhalb der Dachtraeger-Ebene.
	for (float SX : {-1.f, 1.f}) for (float SY : {-1.f, 1.f})
	{
		const FVector LampPos(SX * 4700.f, SY * 3650.f, 2280.f);
		const FRotator Rot = (FVector(0.f, 0.f, 250.f) - LampPos).Rotation();
		Box(World, LampPos, FVector(110, 560, 270), FLinearColor(0.30f, 0.33f, 0.38f), Rot.Yaw, Rot.Pitch, Rot.Roll, 0.5f, nullptr, EBFArenaSurface::Metal);
		for (int32 Col = 0; Col < 3; ++Col) for (int32 Row = 0; Row < 2; ++Row)
		{
			const FVector Local(62.f, (Col - 1) * 175.f, Row == 0 ? -62.f : 62.f);
			const FVector LampWorld = LampPos + Rot.RotateVector(Local);
			Box(World, LampWorld, FVector(12, 150, 100), FLinearColor(4.2f, 4.3f, 4.5f), Rot.Yaw, Rot.Pitch, Rot.Roll, 0.3f, nullptr, EBFArenaSurface::Glow);
		}
	}
	// G2: dezenter Stadion-Nebel (Tiefe fuer ferne Tribuehnen/Licht, keine
	// Physik). Dichte bewusst niedrig, damit Rasen/Farben klar bleiben.
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FTransform(FRotator(0, 0, 0), FVector(0, 0, 0), FVector::OneVector)))
	{
		if (auto* C = Fog->GetComponentByClass<UExponentialHeightFogComponent>())
		{
			C->SetMobility(EComponentMobility::Movable);
			C->SetFogDensity(0.0025f);
			C->SetFogHeightFalloff(0.25f);
			C->SetStartDistance(1500.f);
			C->SetFogMaxOpacity(0.30f);
			C->SetFogInscatteringColor(FLinearColor(0.36f, 0.50f, 0.66f));
			C->SetDirectionalInscatteringColor(FLinearColor(1.0f, 0.94f, 0.84f));
			C->SetDirectionalInscatteringStartDistance(2500.f);
		}
	}
	// Subtiles Bloom + etwas dunklere Belichtung (kein Auswaschen).
	if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity))
	{
		PPV->bUnbound = true;
		PPV->Priority = 0;
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = 0.28f;
		PPV->Settings.bOverride_BloomThreshold = true;
		PPV->Settings.BloomThreshold = 1.3f;
		PPV->Settings.bOverride_AutoExposureMinBrightness = true;
		PPV->Settings.AutoExposureMinBrightness = 1.5f; // EV100 fest; Min = Max deaktiviert Eye Adaptation
		PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
		PPV->Settings.AutoExposureMaxBrightness = 1.5f;
		PPV->Settings.bOverride_AutoExposureBias = true;
		PPV->Settings.AutoExposureBias = 0.0f;
		// G2: Tonemapping/Grade - volle Filmkurve, leichte Saettigung/Kontrast,
		// sanfte Vignette (HUD bleibt unberuehrt, Slate liegt hinter dem Post).
		PPV->Settings.bOverride_ToneCurveAmount = true;
		PPV->Settings.ToneCurveAmount = 1.0f;
		PPV->Settings.bOverride_ColorSaturation = true;
		PPV->Settings.ColorSaturation = FVector4(1.06, 1.06, 1.06, 1.0);
		PPV->Settings.bOverride_ColorContrast = true;
		PPV->Settings.ColorContrast = FVector4(1.04, 1.04, 1.04, 1.0);
		PPV->Settings.bOverride_VignetteIntensity = true;
		PPV->Settings.VignetteIntensity = 0.25f;
	}

	// --- Wandfuss-/Decken-Rampen (P3/P9): exakt FloorWallRamps und
	// WallCeilingRamps aus BFArenaGeometry::Build() als Prozedural-Mesh
	// (gleiche Quelle wie fuer die spaetere Kollision). Nur Optik: die
	// Simulation ist FBFSim, daher NoCollision. Vorherige Rampen-Aktoren
	// (falls Build() mehrfach laeuft) werden vorher entfernt.
	{
		TArray<AActor*> OldRamps;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetName().StartsWith(TEXT("BFArenaRampMesh")) || It->GetName().StartsWith(TEXT("BFArenaCeilRampMesh"))
				|| It->GetName().StartsWith(TEXT("BFArenaGoalCapMesh")) || It->GetName().StartsWith(TEXT("BFArenaGoalNetMesh"))) OldRamps.Add(*It);
		}
		for (AActor* Old : OldRamps) Old->Destroy();

		// G3: Tornetz-Actoren je Tor, erst nach dem Aufraeumen (kein Namens-
		// konflikt bei mehrfachem Build()). Fallback-Balkennetz siehe Tor-Schleife.
		if (UMaterialInterface* NetParent = GetNetParentMaterial())
		{
			for (float Side : {-1.f, 1.f})
			{
				if (UMaterialInstanceDynamic* NetMID = UMaterialInstanceDynamic::Create(NetParent, World))
				{
					NetMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.80f, 0.82f, 0.85f));
					NetMID->SetScalarParameterValue(TEXT("Tiles"), 4.0f);
					CreateGoalNetActor(World, Side, NetMID);
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("G3: Tornetz-Material M_BFNet fehlt - Balkennetz-Fallback aktiv"));
		}

		const BFArenaGeometry::FBFMeshSet Geom = BFArenaGeometry::Build();
		// P9: beide Rampen sichtbar, mit Farbe bewusst abgesetzt von Wand
		// (0.72,0.80,0.88), Rasen und Dachtraegern: Boden-Wand warmgrau-
		// orange, Wand-Decke dunkles Blaugrau. Die Wandkuben reichen
		// zwar bis Z=0, ihre Innenflaeche liegt aber exakt auf der
		// Wandebene (Y=+-FieldHalfWidth / X=+-FieldHalfLength) - die Rampe liegt innen davon
		// (256 uu davor am Boden, 256 uu an der Wand hoch) und wird
		// nicht verdeckt; die Deckenrampe lag bisher gar nicht vor.
		// Physik unveraendert (nur Optik, NoCollision).
		// Rampen-UV sind Welt/100 uu: UVTiling 100/275 ergibt ~275 uu pro Wandkachel.
		CreateArenaRampMesh(World, Geom.FloorWallRamps, TEXT("BFArenaRampMesh"), FLinearColor(0.85f, 0.58f, 0.28f), 0.6f, EBFArenaSurface::Wall, FVector2D(100.f / 275.f, 100.f / 275.f));
		CreateArenaRampMesh(World, Geom.WallCeilingRamps, TEXT("BFArenaCeilRampMesh"), FLinearColor(0.38f, 0.48f, 0.62f), 0.6f, EBFArenaSurface::Wall, FVector2D(100.f / 275.f, 100.f / 275.f));
		// P9-Feedback 11: Rampen-Endkappen an der Toroeffnung sichtbar machen.
		// P12j: Die Endkappen entfallen (Stirnwand-Rampe laeuft zum Torpfosten
		// spitz aus, kein senkrechtes Hindernis mehr); der Filter findet daher
		// keine Dreiecke mehr und legt keinen Actor an. Bleibt als Schutz fuer
		// alte Meshes stehen.
		{
			BFArenaGeometry::FBFMesh GoalCaps;
			GoalCaps.Vertices = Geom.Goals.Vertices;
			for (int32 i = 0; i + 2 < Geom.Goals.Indices.Num(); i += 3)
			{
				const FVector& V0 = Geom.Goals.Vertices[Geom.Goals.Indices[i]];
				const FVector& V1 = Geom.Goals.Vertices[Geom.Goals.Indices[i + 1]];
				const FVector& V2 = Geom.Goals.Vertices[Geom.Goals.Indices[i + 2]];
				const bool bAtGoalSide = FMath::Abs(FMath::Abs(V0.Y) - GoalHalfWidth) < 0.01f
					&& FMath::Abs(FMath::Abs(V1.Y) - GoalHalfWidth) < 0.01f
					&& FMath::Abs(FMath::Abs(V2.Y) - GoalHalfWidth) < 0.01f;
				const bool bBeforeGoalLine = FMath::Abs(V0.X) <= FieldHalfLength + 0.01f
					&& FMath::Abs(V1.X) <= FieldHalfLength + 0.01f
					&& FMath::Abs(V2.X) <= FieldHalfLength + 0.01f;
				if (bAtGoalSide && bBeforeGoalLine)
				{
					GoalCaps.Indices.Add(Geom.Goals.Indices[i]);
					GoalCaps.Indices.Add(Geom.Goals.Indices[i + 1]);
					GoalCaps.Indices.Add(Geom.Goals.Indices[i + 2]);
				}
			}
			CreateArenaRampMesh(World, GoalCaps, TEXT("BFArenaGoalCapMesh"), FLinearColor(0.85f, 0.58f, 0.28f), 0.6f, EBFArenaSurface::Wall, FVector2D(100.f / 275.f, 100.f / 275.f));
			UE_LOG(LogTemp, Log, TEXT("P9-Feedback 11: Tor-Rampenkappen %d Dreiecke sichtbar"), GoalCaps.TriangleCount());
		}
		UE_LOG(LogTemp, Log, TEXT("P9-Rampen: FloorWallRamps %d Dreiecke, WallCeilingRamps %d Dreiecke (Radius %g)"),
			Geom.FloorWallRamps.TriangleCount(), Geom.WallCeilingRamps.TriangleCount(), BFArenaGeometry::FloorWallRampRadius);
	}
	// --- Boost-Pads (Positionen identisch zur Simulation): Ring + leuchtende Scheibe ---
	// P11-6: gemeinsame Quelle BFConfig::BoostPadDefs (gleiche Reihenfolge wie
	// FBFSim::Setup / BFGameMode-Paarung per Index).
	for (int32 i = 0; i < BoostPadCount; ++i)
	{
		const FVector P(BoostPadDefs[i].X, BoostPadDefs[i].Y, 0.f);
		if (BoostPadDefs[i].Big)
		{
			// G1c: Metallgehaeuse + leuchtender Ring + leuchtende Scheibe.
			FBFPadVisual V; V.Big = true; V.Phase = (float)(OutPadVisuals.Num() % 7) * 0.9f;
			V.BaseColor = FLinearColor(1.15f, 0.80f, 0.08f);
			V.RingColor = FLinearColor(1.70f, 1.20f, 0.18f);
			const FLinearColor MetalDark(0.45f, 0.48f, 0.52f);
			V.HousingActor = Cylinder(World, P + FVector(0, 0, 5), PadBigVisualRadius * 1.48f, 10, MetalDark, 0.f, 1.0f, &V.HousingMat, EBFArenaSurface::Metal);
			V.RingActor = Cylinder(World, P + FVector(0, 0, 10.5f), PadBigVisualRadius * 1.27f, 4, V.RingColor, 0.f, 0.3f, &V.RingMat, EBFArenaSurface::Glow);
			V.Actor = Cylinder(World, P + FVector(0, 0, 14), PadBigVisualRadius * 0.95f, 16, V.BaseColor, 0.f, 0.3f, &V.PadMat, EBFArenaSurface::Glow);
			OutPadVisuals.Add(V);
		}
		else
		{
			FBFPadVisual V; V.Big = false; V.Phase = (float)(OutPadVisuals.Num() % 11) * 0.55f;
			V.BaseColor = FLinearColor(0.18f, 1.00f, 1.25f);
			V.RingColor = FLinearColor(0.30f, 1.50f, 1.80f);
			const FLinearColor MetalDark(0.45f, 0.48f, 0.52f);
			V.HousingActor = Cylinder(World, P + FVector(0, 0, 3.5f), PadSmallVisualRadius * 1.55f, 7, MetalDark, 0.f, 1.0f, &V.HousingMat, EBFArenaSurface::Metal);
			V.RingActor = Cylinder(World, P + FVector(0, 0, 7.5f), PadSmallVisualRadius * 1.28f, 3, V.RingColor, 0.f, 0.3f, &V.RingMat, EBFArenaSurface::Glow);
			V.Actor = Cylinder(World, P + FVector(0, 0, 10), PadSmallVisualRadius * 0.92f, 12, V.BaseColor, 0.f, 0.3f, &V.PadMat, EBFArenaSurface::Glow);
			OutPadVisuals.Add(V);
		}
	}
}

void BFArena::SetPadVisible(const FBFPadVisual& Pad, bool Visible)
{
	if (Pad.Actor) Pad.Actor->SetActorHiddenInGame(!Visible);
	if (Pad.RingActor) Pad.RingActor->SetActorHiddenInGame(!Visible);
	if (Pad.HousingActor) Pad.HousingActor->SetActorHiddenInGame(!Visible);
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
