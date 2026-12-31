#include "BFArena.h"
#include "BFSettings.h"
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
#include "BFGrass.h"
#include "ProceduralMeshComponent.h"
#include "EngineUtils.h"
#include "UObject/StrongObjectPtr.h"

using namespace BFConfig;

static float G_BFPadBoost = 1.0f; // L2: wird in ApplyLighting aus dem Preset gesetzt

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

// G3: Glueh-Material der Boost-Pad-Lichtsaeulen (transluzent, unlit, blendet
// nach oben aus; Material /Game/Arena/Materials/M_BFPadGlow).
static UMaterialInterface* GetPadGlowParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFPadGlow")))
			Parent.Reset(Loaded);
	}
	return Parent.IsValid() ? Parent.Get() : nullptr;
}

// G3-Nachtrag 12: Bodenmaterial mit Feldtextur (M_BFField: Rasen + Mähstreifen
// + Team-Flaechen + alle Linien + Mittelkreis als Weltkoordinaten-Maske auf der
// Bodenplatte - eine Ebene, kein Z-Fight; tools/ue/import_g3_field.py).
static UMaterialInterface* GetFieldParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFField")))
			Parent.Reset(Loaded);
	}
	return Parent.IsValid() ? Parent.Get() : nullptr;
}

// Sichtbeton fuer Banden und Rundungen (tools/ue/import_wall.py): projiziert
// aus der Weltposition, braucht weder UVs noch Tangenten.
static UMaterialInterface* GetWallParentMaterial()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_BFWall")))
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
	if (Surface == EBFArenaSurface::Wall)
	{
		if (UMaterialInterface* WallParent = GetWallParentMaterial())
		{
			UMaterialInstanceDynamic* W = UMaterialInstanceDynamic::Create(WallParent, World);
			if (W) W->SetVectorParameterValue(TEXT("Color"), Col);
			return W;
		}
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

static AActor* Box(UWorld* World, const FVector& Loc, const FVector& ScaleCm, FLinearColor Col, float YawDeg = 0.f, float PitchDeg = 0.f, float RollDeg = 0.f, float Rough = 0.85f, UMaterialInstanceDynamic** OutMat = nullptr, EBFArenaSurface Surface = EBFArenaSurface::Plain, bool bCastShadow = false)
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
	M->CastShadow = bCastShadow; // L10: nur Tore/Tribuenen/Dach (Aufrufer true); Himmel/Glas/Pads aus
	const FVector2D Tiling = TilingForBox(ScaleCm, Surface);
	if (OutMat) *OutMat = Paint(World, Col, Rough, Surface, Tiling);
	M->SetMaterial(0, OutMat && *OutMat ? *OutMat : Paint(World, Col, Rough, Surface, Tiling));
	return A;
}

// P15b: massives Wandteil, das vor der Ballkamera zu Glas werden darf.
static void TagWallFade(AActor* Actor)
{
	if (Actor) Actor->Tags.Add(TEXT("BFWallFade"));
}

UMaterialInterface* BFArena::MakeWallFadeMaterial(UWorld* World)
{
	return World ? Paint(World, FLinearColor(0.58f, 0.74f, 0.84f), 0.08f, EBFArenaSurface::Glass) : nullptr;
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

// G3: Lichtsaeule ueber einem Boost-Pad (nur Optik, NoCollision, kein Schatten):
// Engine-Zylinder mit Glueh-Material (M_BFPadGlow blendet mit der Welt-Z nach
// oben aus); steht auf dem Boden, Radius/Height in uu.
static AActor* PadGlowColumn(UWorld* World, const FVector& BasePos, float Radius, float Height, UMaterialInterface* GlowMat)
{
	if (!World || !GlowMat) return nullptr;
	static int32 Seq = 0;
	FActorSpawnParameters SP;
	SP.Name = *FString::Printf(TEXT("BFPadGlow%03d"), ++Seq);
	AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(0.f, 0.f, 0.f), BasePos + FVector(0.f, 0.f, Height * 0.5f), FVector::OneVector), SP);
	if (!A) return nullptr;
	UStaticMeshComponent* M = A->GetStaticMeshComponent();
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder")))
		M->SetStaticMesh(Cyl);
	M->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, Height / 100.f));
	M->SetMobility(EComponentMobility::Movable);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetGenerateOverlapEvents(false);
	M->CastShadow = false;
	M->SetMaterial(0, GlowMat);
	return A;
}

// G3: fuegt ein Dreieck/ein Viereck mit algebraischer Normale in Richtung
// DesiredNormal hinzu (Windung wird bei Bedarf gedreht; die Render-Windung
// tauschen die Tor-/Rampen-Erzeuger wie bei BFArenaGeometry).
static void AddOrientedTri(BFArenaGeometry::FBFMesh& M, const FVector& A, const FVector& B, const FVector& C, const FVector& DesiredNormal)
{
	if ((B - A).Cross(C - A).SizeSquared() < 1e-4f) return; // zusammengefallene Punkte
	FVector Bb = B, Cc = C;
	if ((B - A).Cross(C - A).Dot(DesiredNormal) < 0.f) { Bb = C; Cc = B; }
	const int32 I0 = M.Vertices.Add(A);
	const int32 I1 = M.Vertices.Add(Bb);
	const int32 I2 = M.Vertices.Add(Cc);
	M.Indices.Add(I0); M.Indices.Add(I1); M.Indices.Add(I2);
}

static void AddOrientedQuad(BFArenaGeometry::FBFMesh& M, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& DesiredNormal)
{
	AddOrientedTri(M, A, B, C, DesiredNormal);
	AddOrientedTri(M, A, C, D, DesiredNormal);
}

// Ueberstand des Torrahmens vor der Rampe: unten fast buendig (kein Absatz im
// Uebergang), ab 150 uu Hoehe die vollen 20 uu.
static float BFGoalFrameProud(float Z)
{
	return 4.f + 16.f * FMath::Clamp(Z / 150.f, 0.f, 1.f);
}

// Abgerundeter Torrahmen, goal-lokal (+X ins Tor): oben ein Band um die
// Toroeffnung, unten folgt es der Fahrflaeche - Rampe der Stirnwand, um die
// Pfostenkante herum, in den Tortunnel. Dieselben Stationen und Segmente wie
// die Kollision (BFArenaGeometry), daher deckungsgleich.
static void BuildGoalFrameMesh(BFArenaGeometry::FBFMesh& Out, float XBack)
{
	const float Wi = GoalHalfWidth;
	const float Hi = GoalHeight;
	const float Ri = BFConfig::GoalFrameCornerRadius;
	const float Band = BFConfig::GoalFrameBand;
	const float FootZ = BFArenaGeometry::FloorWallRampRadius; // ab hier senkrecht
	const float XFront = -BFGoalFrameProud(FootZ);
	const int32 ArcN = 8;

	// --- oberer Teil: Pfosten, obere Ecken, Querlatte ---
	auto V3 = [](const FVector2D& P, float X) { return FVector(X, P.X, P.Y); };
	auto AddBand = [&](const FVector2D& P0, const FVector2D& P1, const FVector2D& Q0, const FVector2D& Q1, const FVector2D& OutN)
	{
		const FVector N(0.f, OutN.X, OutN.Y);
		AddOrientedQuad(Out, V3(P0, XFront), V3(P1, XFront), V3(Q1, XFront), V3(Q0, XFront), FVector(-1.f, 0.f, 0.f));
		AddOrientedQuad(Out, V3(P0, XBack), V3(P1, XBack), V3(Q1, XBack), V3(Q0, XBack), FVector(1.f, 0.f, 0.f));
		AddOrientedQuad(Out, V3(P0, XFront), V3(P1, XFront), V3(P1, XBack), V3(P0, XBack), -N);
		AddOrientedQuad(Out, V3(Q0, XFront), V3(Q1, XFront), V3(Q1, XBack), V3(Q0, XBack), N);
	};
	AddBand(FVector2D(-(Wi - Ri), Hi), FVector2D(Wi - Ri, Hi), FVector2D(-(Wi - Ri), Hi + Band), FVector2D(Wi - Ri, Hi + Band), FVector2D(0.f, 1.f));
	for (float S : { -1.f, 1.f })
	{
		AddBand(FVector2D(S * Wi, FootZ), FVector2D(S * Wi, Hi - Ri), FVector2D(S * (Wi + Band), FootZ), FVector2D(S * (Wi + Band), Hi - Ri), FVector2D(S, 0.f));
		const FVector2D C(S * (Wi - Ri), Hi - Ri);
		for (int32 i = 0; i < ArcN; ++i)
		{
			const float A0 = UE_HALF_PI * i / ArcN, A1 = UE_HALF_PI * (i + 1) / ArcN, Am = 0.5f * (A0 + A1);
			const FVector2D D0(S * FMath::Cos(A0), FMath::Sin(A0)), D1(S * FMath::Cos(A1), FMath::Sin(A1));
			AddBand(C + D0 * Ri, C + D1 * Ri, C + D0 * (Ri + Band), C + D1 * (Ri + Band), FVector2D(S * FMath::Cos(Am), FMath::Sin(Am)));
		}
	}

	// --- Fuss: Spalten quer (Rahmen-Aussenkante, Pfostenkante, Stationen um
	// den Pfosten, Rahmen-Rueckseite), Zeilen entlang des Rampenprofils ---
	const int32 Stations = BFArenaGeometry::GoalCornerStations;
	const int32 Segs = BFArenaGeometry::FloorWallRampSegments;
	const int32 Cols = Stations + 3;
	for (float S : { -1.f, 1.f })
	{
		auto ColDir = [&](int32 Col) // Richtung von der Wand ins Freie
		{
			const float Phi = UE_HALF_PI * FMath::Clamp(Col - 1, 0, Stations) / Stations;
			return FVector2D(-FMath::Cos(Phi), -S * FMath::Sin(Phi));
		};
		auto Pt = [&](int32 Col, int32 Row) // Row Segs+1 = Anschluss an den oberen Teil
		{
			const float R = BFArenaGeometry::GoalCornerRadius(FMath::Clamp(Col - 1, 0, Stations));
			const float A = UE_HALF_PI * FMath::Min(Row, Segs) / Segs;
			const float Depth = Row >= Segs ? 0.f : R * (1.f - FMath::Sin(A));
			const float Z = Row > Segs ? FootZ : R * (1.f - FMath::Cos(A));
			const FVector2D D = ColDir(Col);
			const float BaseX = Col == Cols - 1 ? XBack : -BFGoalFrameProud(Z);
			const float BaseY = S * (Col == 0 ? Wi + Band : Wi);
			const float Lift = Row > Segs ? 0.f : 1.5f * (1.f - Z / FootZ);
			return FVector(BaseX + (Col == Cols - 1 ? 0.f : D.X * Depth), BaseY + D.Y * Depth, Z + Lift);
		};
		// Gemeinsame Eckpunkte -> glatte Normalen; einzelne Facetten wuerden
		// den Himmel je fuer sich spiegeln und helle Splitter zeigen.
		const int32 Base = Out.Vertices.Num();
		for (int32 Row = 0; Row <= Segs + 1; ++Row)
			for (int32 Col = 0; Col < Cols; ++Col) Out.Vertices.Add(Pt(Col, Row));
		auto AddGridTri = [&](int32 A, int32 B, int32 C, const FVector& N)
		{
			const FVector Cr = (Out.Vertices[B] - Out.Vertices[A]).Cross(Out.Vertices[C] - Out.Vertices[A]);
			if (Cr.Dot(N) < 0.f) Swap(B, C);
			Out.Indices.Add(A); Out.Indices.Add(B); Out.Indices.Add(C);
		};
		for (int32 Row = 0; Row <= Segs; ++Row)
		{
			for (int32 Col = 0; Col + 1 < Cols; ++Col)
			{
				const FVector2D N2 = ColDir(Col) + ColDir(Col + 1);
				const FVector N(N2.X, N2.Y, 1.f);
				const int32 I = Base + Row * Cols + Col;
				AddGridTri(I, I + 1, I + Cols + 1, N);
				AddGridTri(I, I + Cols + 1, I + Cols, N);
			}
			// Aussenseite und Rueckseite schliessen
			const FVector F0 = Pt(0, Row), F1 = Pt(0, Row + 1), B0 = Pt(Cols - 1, Row), B1 = Pt(Cols - 1, Row + 1);
			AddOrientedQuad(Out, F0, F1, FVector(XBack, F1.Y, F1.Z), FVector(XBack, F0.Y, F0.Z), FVector(0.f, S, 0.f));
			AddOrientedQuad(Out, B0, B1, FVector(XBack, S * (Wi + Band), B1.Z), FVector(XBack, S * (Wi + Band), B0.Z), FVector(1.f, 0.f, 0.f));
		}
	}
}

// LED-Band im Torrahmen (teamfarben): laeuft ueber Querlatte und Pfosten, biegt
// am Fuss nach aussen ab und geht dort in die Aussenlinie (M_BFWall) ueber. Der
// Verlauf wird auf der abgewickelten Flaeche konstruiert (Y, Weglaenge ab
// Rampenfuss), dadurch ist das Band ueberall gleich breit und der Bogen rund.
static void BuildGoalFrameLedMesh(BFArenaGeometry::FBFMesh& Out, float Off0, float Off1)
{
	const float Wi = GoalHalfWidth;
	const float Hi = GoalHeight;
	const float Ri = BFConfig::GoalFrameCornerRadius;
	const float Band = BFConfig::GoalFrameBand;
	const float R = BFArenaGeometry::FloorWallRampRadius;
	const int32 Segs = BFArenaGeometry::FloorWallRampSegments;
	const float ArcLen = UE_HALF_PI * R;
	const float Mid = 0.5f * (Off0 + Off1);
	const float Half = 0.5f * (Off1 - Off0);
	const float FootS = 50.f;  // Abstand der Bandmitte vom Rampenfuss
	const float BendR = 170.f; // Bogenradius auf der abgewickelten Flaeche

	// (Abstand Q von der Pfostenkante, Weglaenge S) -> Punkt knapp vor der Flaeche
	auto Surf = [&](float Sign, const FVector2D& P)
	{
		const float Q = (float)P.X, S = (float)P.Y;
		float Depth = 0.f, Z = R + (S - ArcLen);
		if (S < ArcLen)
		{
			const float J = FMath::Max(0.f, S) / ArcLen * Segs;
			const int32 J0 = FMath::Min(FMath::FloorToInt(J), Segs - 1);
			const float A0 = UE_HALF_PI * J0 / Segs, A1 = UE_HALF_PI * (J0 + 1) / Segs;
			Depth = R * (1.f - FMath::Lerp(FMath::Sin(A0), FMath::Sin(A1), J - J0));
			Z = R * (1.f - FMath::Lerp(FMath::Cos(A0), FMath::Cos(A1), J - J0));
		}
		const float Proud = BFGoalFrameProud(Z) * FMath::Clamp((Band + 25.f - Q) / 20.f, 0.f, 1.f);
		const float Lift = 3.f * FMath::Clamp(1.f - Z / R, 0.f, 1.f);
		return FVector(-(Depth + Proud + 3.f), Sign * (Wi + Q), Z + Lift);
	};
	const FVector Facing(-1.f, 0.f, 0.3f);

	// Querlatte und obere Ecken (flach, vor der Rahmenfront)
	const float XTop = -(BFGoalFrameProud(R) + 3.f);
	AddOrientedQuad(Out, FVector(XTop, -(Wi - Ri), Hi + Off0), FVector(XTop, Wi - Ri, Hi + Off0),
		FVector(XTop, Wi - Ri, Hi + Off1), FVector(XTop, -(Wi - Ri), Hi + Off1), Facing);
	for (float Sign : { -1.f, 1.f })
	{
		const int32 ArcN = 16;
		auto Top = [&](int32 i, float Off)
		{
			const float A = UE_HALF_PI * i / ArcN;
			return FVector(XTop, Sign * (Wi - Ri + (Ri + Off) * FMath::Cos(A)), Hi - Ri + (Ri + Off) * FMath::Sin(A));
		};
		for (int32 i = 0; i < ArcN; ++i)
			AddOrientedQuad(Out, Top(i, Off0), Top(i + 1, Off0), Top(i + 1, Off1), Top(i, Off1), Facing);

		// Mittellinie: Pfosten hinunter, Viertelbogen, Rampe entlang
		TArray<FVector2D> Line, Normal;
		TArray<float> Width;
		auto Add = [&](const FVector2D& P, const FVector2D& N, float W) { Line.Add(P); Normal.Add(N); Width.Add(W); };
		const float TopS = ArcLen + (Hi - Ri - R);
		const float BendS = FootS + BendR;
		for (int32 i = 0; i < 24; ++i) Add(FVector2D(Mid, FMath::Lerp(TopS, BendS, i / 24.f)), FVector2D(1.f, 0.f), Half);
		for (int32 i = 0; i < 32; ++i)
		{
			const float A = UE_HALF_PI * i / 32.f;
			const FVector2D N(FMath::Cos(A), FMath::Sin(A));
			Add(FVector2D(Mid + BendR, BendS) - N * BendR, N, FMath::Lerp(Half, 30.f, i / 32.f));
		}
		// Ab hier uebernimmt die Aussenlinie im Wandmaterial (M_BFWall).
		Add(FVector2D(Mid + BendR, FootS), FVector2D(0.f, 1.f), 30.f);
		for (int32 i = 0; i + 1 < Line.Num(); ++i)
			AddOrientedQuad(Out, Surf(Sign, Line[i] - Normal[i] * Width[i]), Surf(Sign, Line[i + 1] - Normal[i + 1] * Width[i + 1]),
				Surf(Sign, Line[i + 1] + Normal[i + 1] * Width[i + 1]), Surf(Sign, Line[i] + Normal[i] * Width[i]), Facing);
	}
}

// G3: Torraum innen: Seiten/Dach als durchsichtiger Tunnel (OutGlass, Material
// M_ArenaGlass) und die abgerundete Rueckwand in Teamfarbe (OutSolid). Der
// Querschnitt ist ein abgerundetes Rechteck wie die Rahmen-Innenkante (Wi/Hi
// wie BuildGoalFrameMesh, Eckenradius Ri, 8 Segmente deckungsgleich); entlang X
// gezogen, hinten laeuft die gesamte Kontur ueber Rb = 100 ein (Cap bei X = Dt)
// - auch die Unterkante steigt dabei an, so ist die Rueckwand auch unten
// abgerundet. Unterkante bei Off = 0 auf Z = -3 (unter dem Rasen -> kein
// Z-Fight mit dem Boden); Kontur unten geschlossen.
static void BuildGoalInteriorMeshes(BFArenaGeometry::FBFMesh& OutGlass, BFArenaGeometry::FBFMesh& OutSolid)
{
	const float Wi = GoalHalfWidth; // P14: RL-Tormund (war -10), deckungsgleich mit BuildGoals
	const float Hi = GoalHeight;
	const float Ri = 130.f;
	const float Dt = GoalDepth; // = Kollisions-Cap (6000)
	const float Rb = 100.f;
	const float StartX = 40.f; // Rueckseite des Rahmens (XBack), kein Ueberlapp
	const float ZSink = 3.f;
	const int32 ArcN = 8;
	const int32 BackN = 6;

	auto MakeSection = [Wi, Hi, Ri, ArcN, ZSink](float Off, TArray<FVector2D>& Pts)
	{
		Pts.Reset();
		const float W = Wi - Off;
		const float H = Hi - Off;
		const float R = FMath::Max(1.f, Ri - Off);
		const float Zb = -ZSink + Off;
		const float Zc = Zb + R;
		// rechts unten: -90..0 Grad um (W-R, Zc)
		for (int32 i = 0; i <= ArcN; ++i)
		{
			const float a = -UE_HALF_PI + UE_HALF_PI * (float)i / (float)ArcN;
			Pts.Add(FVector2D((W - R) + R * FMath::Cos(a), Zc + R * FMath::Sin(a)));
		}
		// rechte Seite hoch
		Pts.Add(FVector2D(W, H - R));
		// rechts oben: 0..90 Grad um (W-R, H-R)
		for (int32 i = 1; i <= ArcN; ++i)
		{
			const float a = UE_HALF_PI * (float)i / (float)ArcN;
			Pts.Add(FVector2D((W - R) + R * FMath::Cos(a), (H - R) + R * FMath::Sin(a)));
		}
		// oben nach links
		Pts.Add(FVector2D(-(W - R), H));
		// oben links: 90..180 Grad um (-(W-R), H-R)
		for (int32 i = 1; i <= ArcN; ++i)
		{
			const float a = UE_HALF_PI + UE_HALF_PI * (float)i / (float)ArcN;
			Pts.Add(FVector2D(-(W - R) + R * FMath::Cos(a), (H - R) + R * FMath::Sin(a)));
		}
		// linke Seite runter
		Pts.Add(FVector2D(-W, Zc));
		// links unten: 180..270 Grad um (-(W-R), Zc); Unterkante schliesst ueber k1 = (k+1)%N
		for (int32 i = 1; i <= ArcN; ++i)
		{
			const float a = UE_PI + UE_HALF_PI * (float)i / (float)ArcN;
			Pts.Add(FVector2D(-(W - R) + R * FMath::Cos(a), Zc + R * FMath::Sin(a)));
		}
	};

	// Stationen: StartX (gerade) -> Dt-Rb (Beginn hintere Rundung) -> Bogen.
	TArray<float> Xs, Offs;
	Xs.Add(StartX); Offs.Add(0.f);
	Xs.Add(Dt - Rb); Offs.Add(0.f);
	for (int32 i = 1; i <= BackN; ++i)
	{
		const float t = (float)i / (float)BackN * UE_HALF_PI;
		Xs.Add((Dt - Rb) + Rb * FMath::Sin(t));
		Offs.Add(Rb * (1.f - FMath::Cos(t)));
	}
	TArray<TArray<FVector2D>> Secs;
	for (int32 s = 0; s < Xs.Num(); ++s)
	{
		TArray<FVector2D> P;
		MakeSection(Offs[s], P);
		Secs.Add(P);
	}
	// Ring 0 (StartX -> Dt-Rb): durchsichtige Seiten/Dach; Ringe 1..BackN:
	// abgerundete Rueckwand in Teamfarbe.
	for (int32 s = 0; s + 1 < Xs.Num(); ++s)
	{
		BFArenaGeometry::FBFMesh& Out = (s == 0) ? OutGlass : OutSolid;
		const TArray<FVector2D>& A = Secs[s];
		const TArray<FVector2D>& B = Secs[s + 1];
		const int32 N = FMath::Min(A.Num(), B.Num());
		for (int32 k = 0; k < N; ++k)
		{
			const int32 k1 = (k + 1) % N; // geschlossene Kontur (Unterkante zu)
			const FVector VA(Xs[s], A[k].X, A[k].Y);
			const FVector VB(Xs[s], A[k1].X, A[k1].Y);
			const FVector VC(Xs[s + 1], B[k1].X, B[k1].Y);
			const FVector VD(Xs[s + 1], B[k].X, B[k].Y);
			const FVector Mid = (VA + VB + VC + VD) * 0.25f;
			const FVector Center(0.5f * (Xs[s] + Xs[s + 1]), 0.f, 0.5f * Hi);
			AddOrientedQuad(Out, VA, VB, VC, VD, Center - Mid);
		}
	}
	// Rueckwand-Cap (Teamfarbe): Faecher ab Mitte, sichtbare Seite zeigt zum Feld (-X).
	{
		const TArray<FVector2D>& A = Secs.Last();
		const float Xc = Xs.Last();
		const FVector CapCenter(Xc, 0.f, Hi * 0.5f);
		const int32 N = A.Num();
		for (int32 k = 0; k < N; ++k)
		{
			const int32 k1 = (k + 1) % N;
			AddOrientedTri(OutSolid, CapCenter, FVector(Xc, A[k].X, A[k].Y), FVector(Xc, A[k1].X, A[k1].Y), FVector(-1.f, 0.f, 0.f));
		}
	}
}

// Erzeugt einen Tor-Prozeduralmesh-Actor (Side +1 = +X-Tor, -1 = -X-Tor, um
// 180 Grad gedreht): Normale/UV/Render-Windung wie CreateArenaRampMesh,
// NoCollision. L10: bCastShadow nur fuer den Torrahmen (nicht Glas/LED).
static AActor* SpawnTorMeshActor(UWorld* World, const FString& Name, float Side, const BFArenaGeometry::FBFMesh& Mesh,
	FLinearColor Col, float Rough, EBFArenaSurface Surface, const FVector2D& Tiling, float GlassOpacity = -1.f, bool bCastShadow = false)
{
	if (!World || Mesh.IsEmpty()) return nullptr;
	TArray<FVector> Normals;
	Normals.SetNumZeroed(Mesh.Vertices.Num());
	for (int32 i = 0; i + 2 < Mesh.Indices.Num(); i += 3)
	{
		const FVector& A = Mesh.Vertices[Mesh.Indices[i]];
		const FVector& B = Mesh.Vertices[Mesh.Indices[i + 1]];
		const FVector& C = Mesh.Vertices[Mesh.Indices[i + 2]];
		const FVector N = (B - A).Cross(C - A).GetSafeNormal();
		Normals[Mesh.Indices[i]] += N;
		Normals[Mesh.Indices[i + 1]] += N;
		Normals[Mesh.Indices[i + 2]] += N;
	}
	for (FVector& N : Normals) N = N.SizeSquared() > 0.f ? N.GetSafeNormal() : FVector(0, 0, 1);
	TArray<FVector2D> UVs;
	UVs.SetNum(Mesh.Vertices.Num());
	for (int32 i = 0; i < Mesh.Vertices.Num(); ++i)
	{
		const FVector& P = Mesh.Vertices[i];
		const FVector& N = Normals[i];
		UVs[i] = FMath::Abs(N.X) > 0.5f ? FVector2D(P.Y / 100.f, P.Z / 100.f) : FVector2D(P.X / 100.f, (P.Y + P.Z) / 175.f);
	}
	TArray<int32> RenderIndices;
	RenderIndices.Reserve(Mesh.Indices.Num());
	for (int32 i = 0; i + 2 < Mesh.Indices.Num(); i += 3)
	{
		RenderIndices.Add(Mesh.Indices[i]);
		RenderIndices.Add(Mesh.Indices[i + 2]);
		RenderIndices.Add(Mesh.Indices[i + 1]);
	}
	FActorSpawnParameters SP;
	SP.Name = FName(*Name);
	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
	if (!Actor) return nullptr;
	UProceduralMeshComponent* PMC = NewObject<UProceduralMeshComponent>(Actor, *Name);
	Actor->SetRootComponent(PMC);
	Actor->AddOwnedComponent(PMC);
	PMC->RegisterComponent();
	PMC->SetMobility(EComponentMobility::Movable);
	PMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PMC->CastShadow = bCastShadow;
	PMC->CreateMeshSection(0, Mesh.Vertices, RenderIndices, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	PMC->SetMaterial(0, Paint(World, Col, Rough, Surface, Tiling));
	// G3: Glas-Toenung - optionale Grunddeckung (Paint setzt 0,05 fuer Arenaglas)
	if (Surface == EBFArenaSurface::Glass && GlassOpacity >= 0.f)
	{
		if (UMaterialInstanceDynamic* GlassMID = Cast<UMaterialInstanceDynamic>(PMC->GetMaterial(0)))
			GlassMID->SetScalarParameterValue(TEXT("Opacity"), GlassOpacity);
	}
	const FVector Loc(Side * FieldHalfLength, 0.f, 0.f);
	const FRotator Rot(0.f, Side > 0.f ? 0.f : 180.f, 0.f);
	Actor->SetActorLocationAndRotation(Loc, Rot);
	return Actor;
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
	// Aussenlinie im Wandmaterial: nachts heller (ApplyLighting).
	Actor->Tags.Add(TEXT("BFNightRampLed"));
}

void BFArena::Build(UWorld* World, TArray<FBFPadVisual>& OutPadVisuals)
{
	if (!World) return;
	// G1b: farbige PBR-Texturen -> nur neutrale Tints (kein Graustufen-Look).
	// G2: Grass005 (ambientCG CC0) ist bereits saftig-gruen; Tints nur noch
	// leicht aufhellen (vorher 1,35/1,38/1,25 fuer das dunkle Grass002).
	const FLinearColor GrassBase(1.06f, 1.08f, 0.98f);    // Hauptrasen (Mahdstreifen als +17 % im Feldmaterial)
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
	const FLinearColor GoldCol(1.8f, 1.3f, 0.28f);       // HDR: leuchtende Goldkante
	const FLinearColor FrameCol(1.75f, 1.80f, 1.88f);     // heller Stahl-Torrahmen (G2)
	const FLinearColor SkyCol(0.20f, 2.05f, 2.70f);       // HDR-Tuerkis: niedriger Rotanteil haelt die Farbe nach dem Tonemapping saettigt

	// --- Boden: Rasen mit Mahdstreifen (zwei Gruentoeone) ---
	// G3-Nachtrag 12 (Nutzerfeedback "immer noch verschiedene Ebenen"):
	// Mahdstreifen, Team-Flaechen, alle Linien und der Mittelkreis liegen als
	// Feldtextur auf der Bodenplatte (M_BFField, Maske in Weltkoordinaten) -
	// eine Ebene, kein Z-Fight, keine Stufen. Nur die Boost-Pads ragen heraus.
	const float FloorX = FieldHalfLength * 2 + 400.f;
	const float FloorY = FieldHalfWidth * 2 + 400.f;
	if (AActor* FloorActor = Box(World, FVector(0, 0, -25), FVector(FloorX, FloorY, 50), GrassBase, 0.f, 0.f, 0.f, 0.95f, nullptr, EBFArenaSurface::Grass))
	{
		FloorActor->Tags.Add(TEXT("BFNightField"));
		if (UMaterialInterface* FieldParent = GetFieldParentMaterial())
		{
			if (UStaticMeshComponent* FMC = FloorActor->FindComponentByClass<UStaticMeshComponent>())
			{
				if (UMaterialInstanceDynamic* FM = UMaterialInstanceDynamic::Create(FieldParent, World))
				{
					FM->SetVectorParameterValue(TEXT("Color"), GrassBase);
					FM->SetScalarParameterValue(TEXT("Roughness"), 0.96f);
					FM->SetScalarParameterValue(TEXT("Specular"), 0.06f);
					FM->SetVectorParameterValue(TEXT("UVTiling"), FLinearColor(FloorX / 350.f, FloorY / 350.f, 0.f, 0.f));
					// Mähstreifen 1,24/1,06 = 17 % heller (Tints aus G1d).
					FM->SetScalarParameterValue(TEXT("StripeBoost"), 0.1698f);
					if (const FBFArenaSurfaceTextures* Set = GetSurfaceTextures(EBFArenaSurface::Grass))
					{
						if (Set->Base.IsValid()) FM->SetTextureParameterValue(TEXT("Tex"), Set->Base.Get());
						if (Set->Normal.IsValid()) FM->SetTextureParameterValue(TEXT("NormalTex"), Set->Normal.Get());
					}
					FMC->SetMaterial(0, FM);
					UE_LOG(LogTemp, Log, TEXT("G3: Feldtextur-Material auf Bodenplatte gesetzt (M_BFField)"));
				}
			}
		}
	}
	// P9-Feedback 11: Rasenboden bis zur Torrueckwand (X = +-6000, P13) - die
	// Hauptplatte endete bei +-5320, dahinter lag der Torraum ohne Sichtboden.
	for (float Side : {-1.f, 1.f})
	{
		const float X0 = FieldHalfLength + 200.f;
		const float X1 = FieldHalfLength + GoalDepth;
		Box(World, FVector(Side * (X0 + X1) * 0.5f, 0, -25), FVector(X1 - X0, GoalHalfWidth * 2 + 100, 50), GrassBase, 0.f, 0.f, 0.f, 0.95f, nullptr, EBFArenaSurface::Grass);
	}
	// G3-Nachtrag 12: Mahdstreifen, Team-Flaechen (Torraum blau/orange),
	// weisse und teamfarbene Linien, Torraum-Linien, Torlinie und Mittelkreis
	// (Ring 1170..1230 + Punkt 90) berechnet das Bodenmaterial aus der
	// Weltposition (tools/ue/field_hlsl.py) auf der Bodenplatte
	// (M_BFField). Die frueheren Boxen/Cylinder (Z 5,2..13) sind entfallen.

	// --- Seitenwaende (Y): helle Paneele + abwechselnde Akzentstreifen + Goldkante ---
	// P14: Seitenwand nur bis zur Tangente der Eck-Uebergangsrundung
	// (SideWallTangentX = 3595,208), nicht bis FieldHalfLength - sonst
	// stecken die Panels hinter der Ecke. 8 Panels a SideTangencyX*2/8.
	const float SideTangencyX = BFConfig::SideWallTangentX();
	const float PanelW = SideTangencyX * 2.f / 8.f;
	for (float Side : {-1.f, 1.f})
	{
		for (int32 i = 0; i < 8; ++i)
		{
			float Cx = -SideTangencyX + PanelW * 0.5f + i * PanelW;
			// G1b: solid 0..460, Glas 460..FieldHeight (gleiche Dicke/Position).
			TagWallFade(Box(World, FVector(Cx, Side * (FieldHalfWidth + 25), WallSolidTop * 0.5f), FVector(PanelW, 50, WallSolidTop), WallCol, 0.f, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Wall));
			Box(World, FVector(Cx, Side * (FieldHalfWidth + 25), GlassZ), FVector(PanelW, 50, GlassH), GlassCol, 0.f, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
			TagWallFade(Box(World, FVector(Cx, Side * (FieldHalfWidth + 46), 420.f), FVector(PanelW, 60, 90), i % 2 == 0 ? BlueCol : OrangeCol, 0.f, 0.f, 0.f, 0.4f));
			if (i > 0)
				// Dunkler Pfosten voller Hoehe (rahmt das Glas).
				TagWallFade(Box(World, FVector(Cx - PanelW * 0.5f, Side * (FieldHalfWidth + 46), FieldHeight * 0.5f), FVector(18, 60, FieldHeight), WallDark, 0.f, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Metal));
		}
		Box(World, FVector(0, Side * (FieldHalfWidth + 46), FieldHeight - 35.f), FVector(SideTangencyX * 2, 70, 70), GoldCol, 0.f, 0.f, 0.f, 0.35f, nullptr, EBFArenaSurface::Metal);
	}
	// P14: Ecken = 45-Grad-Ebene mit zwei weichen Uebergangsrundungen (gleiche
	// Quelle wie BFArenaGeometry::BuildWallOutline). Jede Eckkante (Bogen-
	// oder Ebenensegment) wird ein Wandkasten: Mitte auf der Kante, um die
	// halbe Dicke (25) nach aussen versetzt, Laenge = Kantenlaenge + kleiner
	// Ueberlapp, Yaw entlang der Tangente D = (B - A).
	{
		const TArray<BFArenaGeometry::FBFWallOutlineEdge> Outline = BFArenaGeometry::BuildWallOutline();
		for (const BFArenaGeometry::FBFWallOutlineEdge& E : Outline)
		{
			if (E.bSide || E.bEnd) continue;
			const FVector2D Mid2 = 0.5f * (E.A + E.B) + E.Out * 25.f;
			const FVector2D D = (E.B - E.A).GetSafeNormal();
			const float SegLen = (E.B - E.A).Size() + 6.f;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
			TagWallFade(Box(World, FVector(Mid2.X, Mid2.Y, WallSolidTop * 0.5f), FVector(SegLen, 50, WallSolidTop), WallCol, Yaw, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Wall));
			Box(World, FVector(Mid2.X, Mid2.Y, GlassZ), FVector(SegLen, 50, GlassH), GlassCol, Yaw, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
			Box(World, FVector(Mid2.X, Mid2.Y, FieldHeight - 35.f), FVector(SegLen, 70, 70), GoldCol, Yaw, 0.f, 0.f, 0.35f, nullptr, EBFArenaSurface::Metal);
		}
	}
	// Stirnwaende mit Toroeffnung + Akzentstreifen + Goldkante
	for (float Side : {-1.f, 1.f})
	{
		FLinearColor TeamCol = Side > 0 ? OrangeCol : BlueCol;
		// P14: Stirnwand nur bis zur Tangente der Eck-Uebergangsrundung
		// (EndWallTangentY = 2571,208), nicht bis FieldHalfWidth.
		float CornerY = BFConfig::EndWallTangentY();
		float SegW = CornerY - GoalHalfWidth;
		for (float SZ : {-1.f, 1.f})
		{
			// G1b: solid 0..460, Glas 460..FieldHeight (gleiche Dicke/Position).
			TagWallFade(Box(World, FVector(Side * (FieldHalfLength + 25), SZ * (GoalHalfWidth + SegW * 0.5f), WallSolidTop * 0.5f), FVector(50, SegW, WallSolidTop), WallCol, 0.f, 0.f, 0.f, 0.55f, nullptr, EBFArenaSurface::Wall));
			Box(World, FVector(Side * (FieldHalfLength + 25), SZ * (GoalHalfWidth + SegW * 0.5f), GlassZ), FVector(50, SegW, GlassH), GlassCol, 0.f, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
			TagWallFade(Box(World, FVector(Side * (FieldHalfLength + 46), SZ * (GoalHalfWidth + SegW * 0.5f), 420.f), FVector(60, SegW, 90), TeamCol, 0.f, 0.f, 0.f, 0.4f));
		}
		// Ueber der Toroeffnung (GoalHeight > 460): vollstaendig Glas.
		Box(World, FVector(Side * (FieldHalfLength + 25), 0, GoalHeight + (FieldHeight - GoalHeight) * 0.5f), FVector(50, GoalHalfWidth * 2, FieldHeight - GoalHeight), GlassCol, 0.f, 0.f, 0.f, 0.08f, nullptr, EBFArenaSurface::Glass);
		Box(World, FVector(Side * (FieldHalfLength + 46), 0, FieldHeight - 35.f), FVector(60, GoalHalfWidth * 2, 70), GoldCol, 0.f, 0.f, 0.f, 0.35f, nullptr, EBFArenaSurface::Metal);
		// G3: Torraum-Boxen entfallen - der Innenraum entsteht weiter unten als
		// ProzeduralMesh (Seiten/Dach durchsichtig, Rueckwand abgerundet in
		// Teamfarbe). Weisse Torlinie am Tormund.
		// G3-Nachtrag 12: Torlinie am Tormund zeichnet das Bodenmaterial (M_BFField).
		// G3: Torrahmen (abgerundet) - die Rahmen-Actoren entstehen weiter unten
		// nach dem Aufraeumen (BFArenaGoalFrameMesh*). Kein Netz mehr: das
		// Masken-Netz flackerte stark und wurde nach Nutzerfeedback entfernt,
		// ebenso die alten Balken-Netzlinien.
	}

	// --- Himmel + offenes Dach aus hellen Traegern (Licht + Himmel sichtbar) ---
	// G2: HDRI-Himmel (T_SkyHDRI, Poly Haven CC0) auf der Himmelsflaeche.
	// M_BFSky tastet die Cube-Map in Blickrichtung ab; ohne HDRI/Material
	// bleibt die bisherige HDR-Tuerkis-Flaeche (SkyCol) als Fallback.
	AActor* SkyBox = Box(World, FVector(0, 0, 3400.f), FVector(120000, 120000, 40), SkyCol, 0.f, 0.f, 0.f, 1.0f);
	if (SkyBox != nullptr) SkyBox->Tags.Add(TEXT("BFNightSky"));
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
		Box(World, FVector(0, Y, FieldHeight + 30.f), FVector(FieldHalfLength * 2 + 400, 260, 120), CeilCol, 0.f, 0.f, 0.f, 0.6f, nullptr, EBFArenaSurface::Ceiling, true);
	for (float X : {-FieldHalfLength, -FieldHalfLength * 0.5f, 0.f, FieldHalfLength * 0.5f, FieldHalfLength})
		Box(World, FVector(X, 0, FieldHeight + 90.f), FVector(260, FieldHalfWidth * 2 + 400, 120), CeilCol, 0.f, 0.f, 0.f, 0.6f, nullptr, EBFArenaSurface::Ceiling, true);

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
			Box(World, FVector(0, YPos, Zc), FVector(FieldHalfLength * 2 + 1200, 500, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete, true);
			int32 SegIdx = 0;
			for (float Cx = -FieldHalfLength - 400.f + 550.f; Cx <= FieldHalfLength + 400.f; Cx += 1200.f, ++SegIdx)
			{
				const FLinearColor BlockCol = (SegIdx + Tier) % 3 == 0 ? BlueCol : ((SegIdx + Tier) % 3 == 1 ? OrangeCol : FLinearColor(0.70f, 0.72f, 0.75f));
				Box(World, FVector(Cx, YPos, Top + 18.f), FVector(1100, 260, 36), BlockCol, 0.f, 0.f, 0.f, 0.85f);
			}
			for (float X = -FieldHalfLength - 400.f; X <= FieldHalfLength + 400.f; X += 340.f)
				Box(World, FVector(X, YPos, Top + 20.f), FVector(90, 90, 40), NextDot(), 0.f, 0.f, 0.f, 0.8f);
			// G3: Torraum-Korridor an der Stirnwand freihalten - die unterste
			// Tribuenenreihe (Tier 0) stiess durch den Torraum (grauer Balken im Tor).
			// Tier 0 der Stirnseiten nur noch links/rechts vom Tor; Sitzbloecke und
			// Zuschauerpunkte im Korridor entfallen.
			const float GoalKeepY = GoalHalfWidth + 120.f;
			if (Tier == 0)
			{
				const float EndMinY = GoalHalfWidth + 100.f;
				const float EndMaxY = FieldHalfWidth + 600.f;
				for (float SY : {-1.f, 1.f})
					Box(World, FVector(XPos, SY * 0.5f * (EndMinY + EndMaxY), Zc), FVector(500, EndMaxY - EndMinY, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete, true);
			}
			else
			{
				Box(World, FVector(XPos, 0, Zc), FVector(500, FieldHalfWidth * 2 + 1200, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete, true);
			}
			SegIdx = 0;
			for (float Cy = -FieldHalfWidth - 400.f + 550.f; Cy <= FieldHalfWidth + 400.f; Cy += 1200.f, ++SegIdx)
			{
				const FLinearColor BlockCol = (SegIdx + Tier) % 3 == 0 ? BlueCol : ((SegIdx + Tier) % 3 == 1 ? OrangeCol : FLinearColor(0.70f, 0.72f, 0.75f));
				if (Tier == 0 && FMath::Abs(Cy) - 550.f < GoalKeepY) continue;
				Box(World, FVector(XPos, Cy, Top + 18.f), FVector(260, 1100, 36), BlockCol, 0.f, 0.f, 0.f, 0.85f);
			}
			for (float Y = -FieldHalfWidth - 400.f; Y <= FieldHalfWidth + 400.f; Y += 340.f)
			{
				if (Tier == 0 && FMath::Abs(Y) < GoalKeepY) continue;
				Box(World, FVector(XPos, Y, Top + 20.f), FVector(90, 90, 40), NextDot(), 0.f, 0.f, 0.f, 0.8f);
			}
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
	if (Sun) Sun->Tags.Add(TEXT("BFNightSun"));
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
	if (Bounce) Bounce->Tags.Add(TEXT("BFNightBounce"));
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
		if (Fill) Fill->Tags.Add(TEXT("BFNightFill"));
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
	if (Sky) Sky->Tags.Add(TEXT("BFNightSkyLight"));
	// Unter der Decke (Z=2048), sonst beleuchten sie nur das Dach.
	// P11-6: Punktlichter mit der Arena horizontal skaliert (P13: 4500 / 3500
	// bei ArenaHorizontalScale 1,0).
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
		if (L) L->Tags.Add(TEXT("BFNightFlood"));
	}
	// G3: sichtbare Flutlicht-Baenke ueber den vier Punktlichtern (reine Optik,
	// NoCollision): dunkles Metallgehaeuse + 6 leuchtende Lampenfelder (HDR-
	// Weiss, Bloom) zur Feldmitte geneigt, unterhalb der Dachtraeger-Ebene.
	for (float SX : {-1.f, 1.f}) for (float SY : {-1.f, 1.f})
	{
		// P13: Lampe mit der Arena zurueck auf Originalmass (Faktor 1/1,15;
		// vorher 4700/3650/2280), unter der Decke 2048.
		const FVector LampPos(SX * 4090.f, SY * 3175.f, 1983.f);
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
		Fog->Tags.Add(TEXT("BFNightFog"));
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
		// Autos (M_CarPBR, Klarlack): Screen-Space-Reflexionen rauschen auf dem
		// Lack; Himmel/Umgebung spiegelt weiter ueber die SkyLight-Cubemap.
		PPV->Settings.bOverride_ScreenSpaceReflectionIntensity = true;
		PPV->Settings.ScreenSpaceReflectionIntensity = 0.f;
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
				|| It->GetName().StartsWith(TEXT("BFArenaGoalCapMesh")) || It->GetName().StartsWith(TEXT("BFArenaGoalFrameMesh")) || It->GetName().StartsWith(TEXT("BFArenaGoalInterior"))) OldRamps.Add(*It);
		}
		for (AActor* Old : OldRamps) Old->Destroy();

		// G3: abgerundeter Torrahmen je Tor, erst nach dem Aufraeumen (kein
		// Namenskonflikt bei mehrfachem Build()). Band in der Torlinien-Ebene,
		// Tiefe 60 wie die frueheren Balken (Feldseite lokal X=-20..+40).
		{
			BFArenaGeometry::FBFMesh FrameMesh;
			BuildGoalFrameMesh(FrameMesh, 40.f);
			// G3: LED-Band im Rahmen (22 uu breit, 1,5 uu vor der Rahmenfront)
			BFArenaGeometry::FBFMesh FrameLedMesh;
			BuildGoalFrameLedMesh(FrameLedMesh, 30.f, 52.f);
			BFArenaGeometry::FBFMesh InteriorGlass, InteriorSolid;
			BuildGoalInteriorMeshes(InteriorGlass, InteriorSolid);
			for (float Side : {-1.f, 1.f})
			{
				// G3: Teamfarbe fuer Torrahmen und hintere Torwand (Orange +X, Blau -X)
				const FLinearColor TeamTint = Side > 0.f ? FLinearColor(1.0f, 0.55f, 0.08f) : FLinearColor(0.10f, 0.45f, 1.0f);
				// G3: Torrahmen jetzt in Teamfarbe (Metall mit kraeftigerem Team-Tint,
				// damit der dunkle Metal038-Ton nicht braun/grau ausfaellt)
				const FLinearColor FrameTint = Side > 0.f ? FLinearColor(2.30f, 1.10f, 0.10f) : FLinearColor(0.30f, 0.80f, 2.30f);
				SpawnTorMeshActor(World, Side > 0.f ? TEXT("BFArenaGoalFrameMeshP") : TEXT("BFArenaGoalFrameMeshM"),
					Side, FrameMesh, FrameTint, 0.3f, EBFArenaSurface::Metal, FVector2D(100.f / 175.f, 100.f / 175.f), -1.f, true);
				// G3: LED-Band im Torrahmen (teamfarben leuchtend: Orange +X, Blau -X)
				const FLinearColor FrameLedCol = Side > 0.f ? FLinearColor(1.80f, 0.50f, 0.02f) : FLinearColor(0.10f, 0.40f, 2.00f);
				if (AActor* GoalLedActor = SpawnTorMeshActor(World, Side > 0.f ? TEXT("BFArenaGoalFrameMeshLedP") : TEXT("BFArenaGoalFrameMeshLedM"),
					Side, FrameLedMesh, FrameLedCol, 0.3f, EBFArenaSurface::Glow, FVector2D(1.f, 1.f)))
				{
					GoalLedActor->Tags.Add(TEXT("BFNightGoalLed"));
				}
				// G3: Torraum - Seiten/Dach durchsichtig (Glas wie die Arenawaende),
				// Rueckwand abgerundet in Teamfarbe.
				SpawnTorMeshActor(World, Side > 0.f ? TEXT("BFArenaGoalInteriorGlassP") : TEXT("BFArenaGoalInteriorGlassM"),
					Side, InteriorGlass, GlassCol, 0.05f, EBFArenaSurface::Glass, FVector2D(1.f, 1.f));
				// G3: hintere Torwand durchsichtig, aber in Teamfarbe getoent (Glas, Grunddeckung 0,22)
				SpawnTorMeshActor(World, Side > 0.f ? TEXT("BFArenaGoalInteriorBackP") : TEXT("BFArenaGoalInteriorBackM"),
					Side, InteriorSolid, TeamTint, 0.05f, EBFArenaSurface::Glass, FVector2D(1.f, 1.f), 0.22f);
			}
		}

		const BFArenaGeometry::FBFMeshSet Geom = BFArenaGeometry::Build();
		// P9: beide Rampen sichtbar. Boden-Wand im selben grauen Sichtbeton wie
		// die Bande (Nutzerwahl 29.12.2026), Wand-Decke dunkles Blaugrau. Die Wandkuben reichen
		// zwar bis Z=0, ihre Innenflaeche liegt aber exakt auf der
		// Wandebene (Y=+-FieldHalfWidth / X=+-FieldHalfLength) - die Rampe liegt innen davon
		// (256 uu davor am Boden, P14: 512 uu an der Wand hoch zur Decke) und wird
		// nicht verdeckt; die Deckenrampe lag bisher gar nicht vor.
		// Physik unveraendert (nur Optik, NoCollision).
		// M_BFWall projiziert aus der Weltposition; UVs zaehlen nur ohne dieses Material.
		// Die Rundung um die Torpfosten zeichnet bereits der Torrahmen auf
		// derselben Flaeche; hier weglassen, sonst flimmern beide ineinander.
		BFArenaGeometry::FBFMesh VisualFloorRamps;
		VisualFloorRamps.Vertices = Geom.FloorWallRamps.Vertices;
		for (int32 i = 0; i + 2 < Geom.FloorWallRamps.Indices.Num(); i += 3)
		{
			bool bAtPost = true;
			for (int32 c = 0; c < 3; ++c)
			{
				const FVector& P = Geom.FloorWallRamps.Vertices[Geom.FloorWallRamps.Indices[i + c]];
				bAtPost &= FMath::Abs(P.Y) <= GoalHalfWidth + 0.01f && FMath::Abs(P.X) >= FieldHalfLength - BFArenaGeometry::FloorWallRampRadius - 0.01f;
			}
			if (bAtPost) continue;
			for (int32 c = 0; c < 3; ++c) VisualFloorRamps.Indices.Add(Geom.FloorWallRamps.Indices[i + c]);
		}
		CreateArenaRampMesh(World, VisualFloorRamps, TEXT("BFArenaRampMesh"), WallCol, 0.6f, EBFArenaSurface::Wall, FVector2D(100.f / 275.f, 100.f / 275.f));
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
			CreateArenaRampMesh(World, GoalCaps, TEXT("BFArenaGoalCapMesh"), WallCol, 0.6f, EBFArenaSurface::Wall, FVector2D(100.f / 275.f, 100.f / 275.f));
			UE_LOG(LogTemp, Log, TEXT("P9-Feedback 11: Tor-Rampenkappen %d Dreiecke sichtbar"), GoalCaps.TriangleCount());
		}
		UE_LOG(LogTemp, Log, TEXT("P9-Rampen: FloorWallRamps Kollision %d / Sicht %d Dreiecke, WallCeilingRamps %d Dreiecke (Radius %g)"),
			Geom.FloorWallRamps.TriangleCount(), VisualFloorRamps.TriangleCount(), Geom.WallCeilingRamps.TriangleCount(), BFArenaGeometry::FloorWallRampRadius);
	}
	// --- Boost-Pads (Positionen identisch zur Simulation) ---
	// G3 (Nutzerfeedback): Pads 20 % kleiner, flach, orange wie eingelassene LEDs.
	// G3-Nachtrag 12: Feldmarkierungen sind jetzt Textur auf dem Boden (Top 0);
	// die Pads ragen als einzige 3D-Lage heraus (flache Hoehe wie Nachtrag 7:
	// LED-Oberkante 7,7 gross / 6,3 klein).
	// Leuchten wie die Referenz: zusaetzlich transparente orange Gluehsaeulen
	// (M_BFPadGlow, nach oben ausblendend): gross = breite Mittelsaeule + 4
	// schmale Ecksaeulen, klein = Mittelsaeule + 2 Seitensaeulen.
	// Nur Optik: PadSmallRadius/PadBigRadius der Simulation bleiben unveraendert.
	UMaterialInterface* GlowParent = GetPadGlowParentMaterial();
	auto MakeGlowMid = [World, GlowParent](float Height, float Opacity) -> UMaterialInstanceDynamic*
	{
		if (!GlowParent) return nullptr;
		UMaterialInstanceDynamic* GM = UMaterialInstanceDynamic::Create(GlowParent, World);
		if (GM)
		{
			GM->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.32f, 0.02f));
			GM->SetScalarParameterValue(TEXT("Intensity"), 1.3f);
			GM->SetScalarParameterValue(TEXT("Height"), Height);
			GM->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		}
		return GM;
	};
	auto AddPadGlow = [&](FBFPadVisual& V, const FVector& Pos, float Radius, float Height, float Opacity)
	{
		if (UMaterialInstanceDynamic* GM = MakeGlowMid(Height, Opacity))
		{
			if (AActor* G = PadGlowColumn(World, Pos, Radius, Height, GM)) V.GlowActors.Add(G);
			if (!V.GlowMat) V.GlowMat = GM; // Hauptsaeule pulsiert in PulsePads mit
		}
	};
	for (int32 i = 0; i < BoostPadCount; ++i)
	{
		const FVector P(BoostPadDefs[i].X, BoostPadDefs[i].Y, 0.f);
		// HDR-Werte bewusst niedrig: hoehere Werte wurden unter Bloom zu Weiss-Gelb
		// ausgewaschen - so bleibt es sattes Orange (LED-Leuchten, kein Scheinwerfer).
		const FLinearColor OrangeLed(1.50f, 0.40f, 0.012f);  // LED-Ring
		const FLinearColor OrangeCore(1.00f, 0.26f, 0.008f); // LED-Mitte
		const FLinearColor MetalDark(0.16f, 0.17f, 0.19f);  // dunkles Gehaeuse
		if (BoostPadDefs[i].Big)
		{
			FBFPadVisual V; V.Big = true; V.Phase = (float)(OutPadVisuals.Num() % 7) * 0.9f;
			V.BaseColor = OrangeCore;
			V.RingColor = OrangeLed;
			const float R = PadBigVisualRadius * 0.8f; // 20 % kleiner (88 statt 110)
			// G3-Nachtrag 12: zurueck auf flach - Gehaeuse 0..7,0, LED 6,1..7,7
			V.HousingActor = Cylinder(World, P + FVector(0, 0, 3.5f), R * 1.48f, 7.f, MetalDark, 0.f, 0.6f, &V.HousingMat, EBFArenaSurface::Metal);
			V.RingActor = Cylinder(World, P + FVector(0, 0, 6.9f), R * 1.27f, 1.6f, V.RingColor, 0.f, 0.3f, &V.RingMat, EBFArenaSurface::Glow);
			V.Actor = Cylinder(World, P + FVector(0, 0, 6.9f), R * 0.32f, 1.6f, V.BaseColor, 0.f, 0.3f, &V.PadMat, EBFArenaSurface::Glow);
			// G3-Feedback: Strahlen kuerzer und glasiger (Hoehe halbiert, Deckung ~ halbiert)
			AddPadGlow(V, P, R * 0.88f, 130.f, 0.30f);
			for (float SX : {-1.f, 1.f}) for (float SY : {-1.f, 1.f})
				AddPadGlow(V, P + FVector(SX * R * 0.98f, SY * R * 0.98f, 0.f), R * 0.28f, 65.f, 0.22f);
			OutPadVisuals.Add(V);
		}
		else
		{
			FBFPadVisual V; V.Big = false; V.Phase = (float)(OutPadVisuals.Num() % 11) * 0.55f;
			V.BaseColor = OrangeCore;
			V.RingColor = OrangeLed;
			const float R = PadSmallVisualRadius * 0.8f; // 20 % kleiner (49,6 statt 62)
			// G3-Nachtrag 12: zurueck auf flach - Gehaeuse 0..5,5, LED 4,9..6,3
			V.HousingActor = Cylinder(World, P + FVector(0, 0, 2.75f), R * 1.55f, 5.5f, MetalDark, 0.f, 0.6f, &V.HousingMat, EBFArenaSurface::Metal);
			V.RingActor = Cylinder(World, P + FVector(0, 0, 5.6f), R * 1.28f, 1.4f, V.RingColor, 0.f, 0.3f, &V.RingMat, EBFArenaSurface::Glow);
			V.Actor = Cylinder(World, P + FVector(0, 0, 5.6f), R * 0.34f, 1.4f, V.BaseColor, 0.f, 0.3f, &V.PadMat, EBFArenaSurface::Glow);
			AddPadGlow(V, P, R * 0.72f, 95.f, 0.28f);
			for (float SX : {-1.f, 1.f})
				AddPadGlow(V, P + FVector(SX * R * 1.32f, 0.f, 0.f), R * 0.24f, 48.f, 0.20f);
			OutPadVisuals.Add(V);
		}
	}
	BFGrass::Build(World);
	ApplyLighting(World, BFResolveNightMode());
}

const FBFLightPreset& BFArena::GetLightPreset(bool bNight)
{
	// Tag: exakt die bisherigen Werte aus Build() (G2). Nacht: erste Fassung,
	// am Autoshot-Bild abgestimmt.
	static FBFLightPreset Day;
	static FBFLightPreset Night;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		Night.SunIntensity = 0.45f;
		Night.SunColor = FLinearColor(0.55f, 0.68f, 1.0f);
		Night.BounceIntensity = 0.30f;
		Night.BounceColor = FLinearColor(0.30f, 0.40f, 0.65f);
		Night.FillIntensity = 0.45f;
		Night.FillColor = FLinearColor(0.40f, 0.52f, 0.80f);
		Night.SkyLightIntensity = 0.65f;
		Night.SkyLightColor = FLinearColor(0.65f, 0.75f, 1.0f);
		Night.SkyLightLowerHemisphere = FLinearColor(0.04f, 0.05f, 0.08f);
		Night.SkyIntensity = 0.14f;
		Night.SkyTint = FLinearColor(0.16f, 0.25f, 0.52f);
		Night.FloodIntensity = 240000.f;
		Night.FloodRadius = 16000.f;
		Night.FloodColor = FLinearColor(1.0f, 0.98f, 0.94f);
		Night.FogDensity = 0.0025f;
		Night.FogInscatter = FLinearColor(0.02f, 0.035f, 0.07f);
		Night.FogDirectional = FLinearColor(0.10f, 0.14f, 0.28f);
		Night.LedIntensity = 14.0f;
		Night.PadBoost = 2.4f;
		Night.GoalLedBoost = 2.5f;
	}
	return bNight ? Night : Day;
}

void BFArena::ApplyLighting(UWorld* World, bool bNight)
{
	if (!World) return;
	const FBFLightPreset& P = GetLightPreset(bNight);
	G_BFPadBoost = P.PadBoost;
	int32 Count = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (A->ActorHasTag(TEXT("BFNightSky")))
		{
			if (UStaticMeshComponent* M = A->FindComponentByClass<UStaticMeshComponent>())
			{
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(M->GetMaterial(0)))
				{
					MID->SetScalarParameterValue(TEXT("Intensity"), P.SkyIntensity);
					MID->SetVectorParameterValue(TEXT("Tint"), P.SkyTint);
				}
			}
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightSun")))
		{
			if (UDirectionalLightComponent* C = A->GetComponentByClass<UDirectionalLightComponent>()) { C->SetIntensity(P.SunIntensity); C->SetLightColor(P.SunColor); }
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightBounce")))
		{
			if (UDirectionalLightComponent* C = A->GetComponentByClass<UDirectionalLightComponent>()) { C->SetIntensity(P.BounceIntensity); C->SetLightColor(P.BounceColor); }
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightFill")))
		{
			if (UDirectionalLightComponent* C = A->GetComponentByClass<UDirectionalLightComponent>()) { C->SetIntensity(P.FillIntensity); C->SetLightColor(P.FillColor); }
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightSkyLight")))
		{
			if (USkyLightComponent* C = A->GetComponentByClass<USkyLightComponent>())
			{
				C->SetIntensity(P.SkyLightIntensity);
				C->SetLightColor(P.SkyLightColor);
				C->LowerHemisphereColor = P.SkyLightLowerHemisphere;
				C->RecaptureSky();
			}
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightFlood")))
		{
			if (UPointLightComponent* C = A->GetComponentByClass<UPointLightComponent>())
			{
				C->SetIntensity(P.FloodIntensity);
				C->SetAttenuationRadius(P.FloodRadius);
				C->SetLightColor(P.FloodColor);
			}
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightFog")))
		{
			if (UExponentialHeightFogComponent* C = A->GetComponentByClass<UExponentialHeightFogComponent>())
			{
				C->SetFogDensity(P.FogDensity);
				C->SetFogInscatteringColor(P.FogInscatter);
				C->SetDirectionalInscatteringColor(P.FogDirectional);
			}
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightField")))
		{
			if (UStaticMeshComponent* M = A->FindComponentByClass<UStaticMeshComponent>())
			{
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(M->GetMaterial(0)))
					MID->SetScalarParameterValue(TEXT("LedIntensity"), P.LedIntensity);
			}
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightRampLed")))
		{
			if (UProceduralMeshComponent* PMC = A->FindComponentByClass<UProceduralMeshComponent>())
			{
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(PMC->GetMaterial(0)))
					MID->SetScalarParameterValue(TEXT("LedBoost"), P.GoalLedBoost);
			}
			++Count;
		}
		else if (A->ActorHasTag(TEXT("BFNightGoalLed")))
		{
			if (UProceduralMeshComponent* PMC = A->FindComponentByClass<UProceduralMeshComponent>())
			{
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(PMC->GetMaterial(0)))
				{
					const FLinearColor Base = A->GetActorLocation().X > 0.f ? FLinearColor(1.80f, 0.50f, 0.02f) : FLinearColor(0.10f, 0.40f, 2.00f);
					MID->SetVectorParameterValue(TEXT("Color"), Base * (1.0f + 0.6f * P.GoalLedBoost)); // wie die Aussenlinie in M_BFWall
				}
			}
			++Count;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("G4-Nacht: Lichtpreset %s (%d Actors)"), bNight ? TEXT("NACHT") : TEXT("TAG"), Count);
}

void BFArena::SetPadVisible(FBFPadVisual& Pad, bool Visible)
{
	// G3-Feedback: eingesammelte Pads verschwinden NICHT mehr - Gehaeuse und LED-
	// Scheiben bleiben sichtbar, aber die LEDs gehen aus (dunkel) und die
	// Gluehsaeulen werden ausgeblendet. Beim Respawn leuchten sie wieder.
	if (Pad.bGlowing == Visible) return;
	Pad.bGlowing = Visible;
	if (Visible)
	{
		if (Pad.PadMat) Pad.PadMat->SetVectorParameterValue(TEXT("Color"), Pad.BaseColor * G_BFPadBoost);
		if (Pad.RingMat) Pad.RingMat->SetVectorParameterValue(TEXT("Color"), Pad.RingColor * G_BFPadBoost);
	}
	else
	{
		if (Pad.PadMat) Pad.PadMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.045f, 0.045f, 0.050f));
		if (Pad.RingMat) Pad.RingMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.055f, 0.055f, 0.060f));
	}
	for (AActor* Glow : Pad.GlowActors) if (Glow) Glow->SetActorHiddenInGame(!Visible);
}

void BFArena::PulsePads(const TArray<FBFPadVisual>& Pads, float TimeSeconds)
{
	for (const FBFPadVisual& P : Pads)
	{
		if (!P.Actor || !P.bGlowing) continue; // dunkle Pads nicht mitpulsieren
		float Pulse = 0.9f + 0.1f * FMath::Sin(TimeSeconds * 2.5f + P.Phase);
		const float Boost = G_BFPadBoost;
		if (P.PadMat) P.PadMat->SetVectorParameterValue(TEXT("Color"), P.BaseColor * ((0.85f + 0.3f * Pulse) * Boost));
		if (P.RingMat) P.RingMat->SetVectorParameterValue(TEXT("Color"), P.RingColor * ((0.9f + 0.2f * FMath::Sin(TimeSeconds * 3.0f + P.Phase)) * Boost));
		// G3: Gluehsaeulen atmen mit (Intensitaet ca. 1,2..1,8)
		if (P.GlowMat) P.GlowMat->SetScalarParameterValue(TEXT("Intensity"), 1.3f * Boost * (0.85f + 0.3f * Pulse));
	}
}
