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

// G3: abgerundeter Torrahmen (Nutzerfeedback: statt Balken und flackerndem
// Netz): flaches Band entlang eines Rechtecks mit vier gerundeten Ecken in der
// Torlinien-Ebene (Y,Z), Tiefe X von XFront (Feldseite) bis XBack. Goal-Lokal:
// +X ins Tor. Wi/Hi = lichte Innenmasse, Ri = innerer Eckenradius, Band =
// Rahmenbreite nach aussen; die unteren Ecken laufen in den Boden (Band unten
// unter Z=0). Algebraische Normalen zeigen zur sichtbaren Seite (wie
// BFArenaGeometry; Render-Windung wird beim Erzeugen getauscht).
static void BuildGoalFrameMesh(BFArenaGeometry::FBFMesh& Out, float XFront, float XBack)
{
	const float Wi = GoalHalfWidth - 10.f;  // lichte halbe Breite innen
	const float Hi = GoalHeight - 10.f;     // lichte Hoehe innen
	const float Ri = BFConfig::GoalFrameCornerRadius;
	const float Band = BFConfig::GoalFrameBand;
	const float FootR = BFConfig::GoalFrameFootRadius;
	const float Toe = BFConfig::GoalFrameToeRadius;
	const int32 ArcN = 8;
	const int32 FootN = 16;
	const float Ro = Ri + Band;

	struct FSeg { FVector2D P0, P1, Q0, Q1, OutN; };
	TArray<FSeg> Segs;

	auto AddStraight = [&Segs, Band](const FVector2D& A, const FVector2D& B, const FVector2D& OutN)
	{
		FSeg S; S.P0 = A; S.P1 = B; S.OutN = OutN;
		S.Q0 = A + OutN * Band; S.Q1 = B + OutN * Band;
		Segs.Add(S);
	};
	auto AddArc = [&Segs, Ri, Ro, ArcN](const FVector2D& C, float A0, float A1)
	{
		for (int32 i = 0; i < ArcN; ++i)
		{
			const float a0 = A0 + (A1 - A0) * (float)i / (float)ArcN;
			const float a1 = A0 + (A1 - A0) * (float)(i + 1) / (float)ArcN;
			const FVector2D d0(FMath::Cos(a0), FMath::Sin(a0));
			const FVector2D d1(FMath::Cos(a1), FMath::Sin(a1));
			FSeg S;
			S.P0 = C + d0 * Ri; S.P1 = C + d1 * Ri;
			S.Q0 = C + d0 * Ro; S.Q1 = C + d1 * Ro;
			const float am = 0.5f * (a0 + a1);
			S.OutN = FVector2D(FMath::Cos(am), FMath::Sin(am));
			Segs.Add(S);
		}
	};
	// R2: untere Ecken - Innenbogen (Radius Ri um (Wi-Ri, Ri)) und Aussen-Flare
	// (Radius FootR um (Wi+Band+FootR, FootR), 270 -> 180 Grad) synchron ueber
	// FootN Segmente. Beide enden oben bei (Wi bzw. Wi+Band, Ri) und unten
	// tangential am Boden (Aussenkante Q bei Wi+Band+FootR). So laeuft der
	// Pfostenfuss weich nach aussen in den Boden und schliesst an die Sicht-Rampe an.
	auto AddBottomCorner = [&Segs, Ri, Wi, Band, FootR, FootN](float Sign)
	{
		const FVector2D CIn(Wi - Ri, Ri);
		const FVector2D COut(Wi + Band + FootR, FootR);
		auto InnerPt = [&CIn, Ri](float t)
		{
			const float a = -UE_HALF_PI + t * UE_HALF_PI;
			return CIn + FVector2D(FMath::Cos(a), FMath::Sin(a)) * Ri;
		};
		auto OuterPt = [&COut, FootR](float t)
		{
			const float b = 1.5f * UE_PI - t * UE_HALF_PI;
			return COut + FVector2D(FMath::Cos(b), FMath::Sin(b)) * FootR;
		};
		for (int32 i = 0; i < FootN; ++i)
		{
			const float t0 = (float)i / (float)FootN;
			const float t1 = (float)(i + 1) / (float)FootN;
			FSeg S;
			S.P0 = InnerPt(t0); S.P1 = InnerPt(t1);
			S.Q0 = OuterPt(t0); S.Q1 = OuterPt(t1);
			if (Sign < 0.f)
			{
				S.P0.X = -S.P0.X; S.P1.X = -S.P1.X;
				S.Q0.X = -S.Q0.X; S.Q1.X = -S.Q1.X;
			}
			const FVector2D NVec = 0.5f * (S.Q0 + S.Q1) - 0.5f * (S.P0 + S.P1);
			const float NLen = NVec.Size();
			S.OutN = NLen > 1e-4f ? NVec / NLen : FVector2D(Sign, 0.f);
			Segs.Add(S);
		}
	};
	// Kontur: unten rechts, rechte Seite, rechts oben, oben, links oben,
	// linke Seite, unten links. KEINE untere Gerade (Rasenebene).
	AddBottomCorner(1.f);
	AddStraight(FVector2D(Wi, Ri), FVector2D(Wi, Hi - Ri), FVector2D(1.f, 0.f));
	AddArc(FVector2D(Wi - Ri, Hi - Ri), 0.f, UE_HALF_PI);
	AddStraight(FVector2D(Wi - Ri, Hi), FVector2D(-(Wi - Ri), Hi), FVector2D(0.f, 1.f));
	AddArc(FVector2D(-(Wi - Ri), Hi - Ri), UE_HALF_PI, UE_PI);
	AddStraight(FVector2D(-Wi, Hi - Ri), FVector2D(-Wi, Ri), FVector2D(-1.f, 0.f));
	AddBottomCorner(-1.f);

	auto V3 = [](const FVector2D& P, float X) { return FVector(X, (float)P.X, (float)P.Y); };
	// R2: Front-Rundung (Toe) - Feldseite ist lokales -X (XFront negativ).
	// Fuer Hoehen Z < Toe wandert die Frontflaeche um Off(Z) nach vorn und
	// landet bei Z = 0 tangential auf dem Rasen.
	auto FrontX = [Toe, XFront](float Z)
	{
		if (Z >= Toe) return XFront;
		const float D = Toe - Z;
		const float Off = Toe - FMath::Sqrt(FMath::Max(0.f, Toe * Toe - D * D));
		return XFront - Off;
	};
	auto AddQuad = [&Out](const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Normal)
	{
		AddOrientedQuad(Out, A, B, C, D, Normal);
	};
	for (const FSeg& S : Segs)
	{
		const FVector OutN3(0.f, (float)S.OutN.X, (float)S.OutN.Y);
		const float FP0 = FrontX((float)S.P0.Y), FP1 = FrontX((float)S.P1.Y);
		const float FQ0 = FrontX((float)S.Q0.Y), FQ1 = FrontX((float)S.Q1.Y);
		// Vorderseite (Feldseite): Normale -X, folgt der Toe-Rundung
		AddQuad(V3(S.P0, FP0), V3(S.P1, FP1), V3(S.Q1, FQ1), V3(S.Q0, FQ0), FVector(-1.f, 0.f, 0.f));
		// Rueckseite (Torseite, X = XBack): Normale +X
		AddQuad(V3(S.P0, XBack), V3(S.P1, XBack), V3(S.Q1, XBack), V3(S.Q0, XBack), FVector(1.f, 0.f, 0.f));
		// Innenflaeche (zur Oeffnung): Normale -OutN
		AddQuad(V3(S.P0, FP0), V3(S.P1, FP1), V3(S.P1, XBack), V3(S.P0, XBack), -OutN3);
		// Aussenflaeche: Normale +OutN
		AddQuad(V3(S.Q0, FQ0), V3(S.Q1, FQ1), V3(S.Q1, XBack), V3(S.Q0, XBack), OutN3);
	}
}

// G3: LED-Band im Torrahmen (teamfarben leuchtend, wie die Pad-LEDs): schmales
// Band auf der Rahmen-Vorderseite entlang derselben abgerundeten Kontur.
// Off0/Off1 = Abstand des Bandes von der Rahmen-Innenkante (nach aussen),
// XPlane = Ebene vor der Rahmenfront (lokal, negativ = Feldseite).
static void BuildGoalFrameLedMesh(BFArenaGeometry::FBFMesh& Out, float XPlane, float Off0, float Off1)
{
	const float Wi = GoalHalfWidth - 10.f;
	const float Hi = GoalHeight - 10.f;
	const float Ri = 130.f;
	const int32 ArcN = 8;

	struct FSeg { FVector2D A0, A1, B0, B1; };
	TArray<FSeg> Segs;
	auto AddStraight = [&Segs, Off0, Off1](const FVector2D& P0, const FVector2D& P1, const FVector2D& OutN)
	{
		FSeg S;
		S.A0 = P0 + OutN * Off0; S.A1 = P1 + OutN * Off0;
		S.B0 = P0 + OutN * Off1; S.B1 = P1 + OutN * Off1;
		Segs.Add(S);
	};
	auto AddArc = [&Segs, Ri, ArcN, Off0, Off1](const FVector2D& C, float A0, float A1)
	{
		const float r0 = Ri + Off0;
		const float r1 = Ri + Off1;
		for (int32 i = 0; i < ArcN; ++i)
		{
			const float a0 = A0 + (A1 - A0) * (float)i / (float)ArcN;
			const float a1 = A0 + (A1 - A0) * (float)(i + 1) / (float)ArcN;
			const FVector2D d0(FMath::Cos(a0), FMath::Sin(a0));
			const FVector2D d1(FMath::Cos(a1), FMath::Sin(a1));
			FSeg S;
			S.A0 = C + d0 * r0; S.A1 = C + d1 * r0;
			S.B0 = C + d0 * r1; S.B1 = C + d1 * r1;
			Segs.Add(S);
		}
	};
	// Kontur wie beim Rahmen (Wi/Hi/Ri; der Eckenradius waechst mit dem Offset mit).
	AddStraight(FVector2D(-(Wi - Ri), 0.f), FVector2D(Wi - Ri, 0.f), FVector2D(0.f, -1.f));
	AddArc(FVector2D(Wi - Ri, Ri), -UE_HALF_PI, 0.f);
	AddStraight(FVector2D(Wi, Ri), FVector2D(Wi, Hi - Ri), FVector2D(1.f, 0.f));
	AddArc(FVector2D(Wi - Ri, Hi - Ri), 0.f, UE_HALF_PI);
	AddStraight(FVector2D(Wi - Ri, Hi), FVector2D(-(Wi - Ri), Hi), FVector2D(0.f, 1.f));
	AddArc(FVector2D(-(Wi - Ri), Hi - Ri), UE_HALF_PI, UE_PI);
	AddStraight(FVector2D(-Wi, Hi - Ri), FVector2D(-Wi, Ri), FVector2D(-1.f, 0.f));
	AddArc(FVector2D(-(Wi - Ri), Ri), UE_PI, 1.5f * UE_PI);

	auto V3 = [](const FVector2D& P, float X) { return FVector(X, (float)P.X, (float)P.Y); };
	// R2: LED-Band folgt der Front-Rundung (Toe) bis auf den Boden.
	const float Toe = BFConfig::GoalFrameToeRadius;
	auto LedX = [Toe, XPlane](float Z)
	{
		if (Z >= Toe) return XPlane;
		const float D = Toe - Z;
		return XPlane - (Toe - FMath::Sqrt(FMath::Max(0.f, Toe * Toe - D * D)));
	};
	for (const FSeg& S : Segs)
		AddOrientedQuad(Out, V3(S.A0, LedX((float)S.A0.Y)), V3(S.A1, LedX((float)S.A1.Y)), V3(S.B1, LedX((float)S.B1.Y)), V3(S.B0, LedX((float)S.B0.Y)), FVector(-1.f, 0.f, 0.f));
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
	const float Wi = GoalHalfWidth - 10.f;
	const float Hi = GoalHeight - 10.f;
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
// NoCollision, CastShadow aus (nur Optik). Material via Paint().
static AActor* SpawnTorMeshActor(UWorld* World, const FString& Name, float Side, const BFArenaGeometry::FBFMesh& Mesh,
	FLinearColor Col, float Rough, EBFArenaSurface Surface, const FVector2D& Tiling, float GlassOpacity = -1.f)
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
	PMC->CastShadow = false;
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
	// (Ring 1170..1230 + Punkt 90) stehen in der Feldtextur (T_FieldMask +
	// T_FieldStripe, tools/art/gen_field_mask.ps1) auf der Bodenplatte
	// (M_BFField). Die frueheren Boxen/Cylinder (Z 5,2..13) sind entfallen.

	// --- Seitenwaende (Y): helle Paneele + abwechselnde Akzentstreifen + Goldkante ---
	// P9-Feedback 10: Seitenwand nur bis zur Bogen-Tangenz X (FieldHalfLength -
	// CornerRadius = 3968, P13), nicht mehr bis FieldHalfLength - sonst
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
		// Stirnwand (CornerY = FieldHalfWidth - CornerRadius = 2944, P13), nicht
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
		// G3: Torraum-Boxen entfallen - der Innenraum entsteht weiter unten als
		// ProzeduralMesh (Seiten/Dach durchsichtig, Rueckwand abgerundet in
		// Teamfarbe). Weisse Torlinie am Tormund.
		// G3-Nachtrag 12: Torlinie am Tormund steht in der Feldtextur (T_FieldMask).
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
					Box(World, FVector(XPos, SY * 0.5f * (EndMinY + EndMaxY), Zc), FVector(500, EndMaxY - EndMinY, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete);
			}
			else
			{
				Box(World, FVector(XPos, 0, Zc), FVector(500, FieldHalfWidth * 2 + 1200, 260), Tier % 2 ? StandCol2 : StandCol, 0.f, 0.f, 0.f, 0.85f, nullptr, EBFArenaSurface::Concrete);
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
			BuildGoalFrameMesh(FrameMesh, -20.f, 40.f);
			// G3: LED-Band im Rahmen (22 uu breit, 1,5 uu vor der Rahmenfront)
			BFArenaGeometry::FBFMesh FrameLedMesh;
			BuildGoalFrameLedMesh(FrameLedMesh, -21.5f, 30.f, 52.f);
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
					Side, FrameMesh, FrameTint, 0.3f, EBFArenaSurface::Metal, FVector2D(100.f / 175.f, 100.f / 175.f));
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
		// P9: beide Rampen sichtbar, mit Farbe bewusst abgesetzt von Wand
		// (0.72,0.80,0.88), Rasen und Dachtraegern: Boden-Wand warmgrau-
		// orange, Wand-Decke dunkles Blaugrau. Die Wandkuben reichen
		// zwar bis Z=0, ihre Innenflaeche liegt aber exakt auf der
		// Wandebene (Y=+-FieldHalfWidth / X=+-FieldHalfLength) - die Rampe liegt innen davon
		// (256 uu davor am Boden, 256 uu an der Wand hoch) und wird
		// nicht verdeckt; die Deckenrampe lag bisher gar nicht vor.
		// Physik unveraendert (nur Optik, NoCollision).
		// Rampen-UV sind Welt/100 uu: UVTiling 100/275 ergibt ~275 uu pro Wandkachel.
		const BFArenaGeometry::FBFMesh VisualFloorRamps = BFArenaGeometry::BuildVisualFloorWallRamps();
		CreateArenaRampMesh(World, VisualFloorRamps, TEXT("BFArenaRampMesh"), FLinearColor(0.85f, 0.58f, 0.28f), 0.6f, EBFArenaSurface::Wall, FVector2D(100.f / 275.f, 100.f / 275.f));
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
		else if (A->ActorHasTag(TEXT("BFNightGoalLed")))
		{
			if (UProceduralMeshComponent* PMC = A->FindComponentByClass<UProceduralMeshComponent>())
			{
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(PMC->GetMaterial(0)))
				{
					const FLinearColor Base = A->GetActorLocation().X > 0.f ? FLinearColor(1.80f, 0.50f, 0.02f) : FLinearColor(0.10f, 0.40f, 2.00f);
					MID->SetVectorParameterValue(TEXT("Color"), Base * P.GoalLedBoost);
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
