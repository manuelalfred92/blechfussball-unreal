#include "BFCarActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Math/RotationMatrix.h"
#include "BFConfig.h"
#include "BFDebug.h"
#include "BFPhysics.h"
#include "BFCarUserData.h"
#include "BFCarCatalog.h"
#include "BFSettings.h"

namespace
{
	// Sicht-Dachhoehe des Nutzer-Modells relativ zur Sichtmitte (Actor-Ursprung
	// seit P9-Feedback 11): Dach Z=+40,68 relativ zur Modellmitte
	// (81,4 cm ueber dem Boden = 23,69 ueber SimPos), P11-3 mit
	// CarVisualScale skaliert (44,75 ueber der Modellmitte). Fuer
	// NameTag/DebugBackendText oberhalb des sichtbaren Dachs.
	float CarVisualRoofZ()
	{
		return BFConfig::CarUserRoofZ * BFConfig::BFCarVisualScaleZRuntime();
	}

	// P11-2: Modell-Lokal-Wert V (relativ zur Modellmitte) als Kinder-
	// Versatz relativ zum Actor-Ursprung: Modus 1 Actor = SimPos, daher
	// +CarVisualOffset; Modus 0 Actor = Sichtmitte, daher unveraendert.
	FVector VisualChildLocal(const FVector& ModelLocal, bool bNewPivot)
	{
		return bNewPivot ? ModelLocal + BFConfig::BFCarVisualOffset() : ModelLocal;
	}

	struct FCarObjGroup
	{
		FString Name;
		TArray<TArray<int32>> Faces; // globale (1-basierte) Vertex-Indizes
	};

	// Liest v/vt/vn/f. convert_car_user.py schreibt pro Gruppe v-, vt- und
	// vn-Bloecke mit identischer Reihenfolge; vt/vn-Indizes der Faces
	// entsprechen daher exakt den v-Indizes (gleiches Offset-System).
	bool ParseCarObj(const FString& Text, TArray<FVector>& OutVerts,
		TArray<FVector2D>& OutUVs, TArray<FVector>& OutNormals,
		TArray<FCarObjGroup>& OutGroups)
	{
		OutVerts.Reset();
		OutUVs.Reset();
		OutNormals.Reset();
		OutGroups.Reset();
		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), false);
		FCarObjGroup* Current = nullptr;
		for (const FString& RawLine : Lines)
		{
			FString Line = RawLine.TrimStartAndEnd();
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
			TArray<FString> Tok;
			Line.ParseIntoArrayWS(Tok, nullptr, true);
			if (Tok.Num() < 2) continue;
			if (Tok[0] == TEXT("g") && Tok.Num() >= 2)
			{
				OutGroups.Add(FCarObjGroup());
				OutGroups.Last().Name = Tok[1];
				Current = &OutGroups.Last();
			}
			else if (Tok[0] == TEXT("v") && Tok.Num() >= 4)
			{
				OutVerts.Add(FVector(FCString::Atod(*Tok[1]), FCString::Atod(*Tok[2]), FCString::Atod(*Tok[3])));
			}
			else if (Tok[0] == TEXT("vt") && Tok.Num() >= 3)
			{
				OutUVs.Add(FVector2D(FCString::Atod(*Tok[1]), FCString::Atod(*Tok[2])));
			}
			else if (Tok[0] == TEXT("vn") && Tok.Num() >= 4)
			{
				OutNormals.Add(FVector(FCString::Atod(*Tok[1]), FCString::Atod(*Tok[2]), FCString::Atod(*Tok[3])));
			}
			else if (Tok[0] == TEXT("f") && Current && Tok.Num() >= 4)
			{
				TArray<int32> Face;
				for (int32 i = 1; i < Tok.Num(); ++i)
				{
					// "idx", "idx/vt", "idx//vn", "idx/vt/vn" -> nur idx.
					// Find() ohne Slash liefert -1: dann der ganze Token.
					const int32 Slash = Tok[i].Find(TEXT("/"), ESearchCase::IgnoreCase);
					const FString Head = Slash >= 0 ? Tok[i].Left(Slash) : Tok[i];
					const int32 Idx = FCString::Atoi(*Head);
					if (Idx != 0) Face.Add(Idx);
				}
				if (Face.Num() >= 3) Current->Faces.Add(Face);
			}
			// mtllib/usemtl: fuer das Sichtmodell nicht benoetigt.
		}
		return OutVerts.Num() > 0 && !OutGroups.IsEmpty();
	}

	bool LoadCarObjText(FString& OutText, FString& OutSource)
	{
		// Dateivarianten zuerst (aktuelle Generator-Quelle im Projekt;
		// Content\Art nur, falls jemand die Datei dorthin kopiert hat -
		// Content bleibt fuer assetgate sonst UE-generierte Assets).
		// Erst danach die eingebettete Kopie (BFCarUserData.h), damit ein
		// paketierter Build ohne Projektbaum ebenfalls ein Auto zeigt.
		const FString ExecDir = FPaths::GetPath(FPlatformProcess::ExecutablePath());
		const TArray<FString> Candidates = {
			FPaths::ProjectDir() / TEXT("tools/art/out/bf_car_user.obj"),
			FPaths::ProjectContentDir() / TEXT("Art/bf_car_user.obj"),
			ExecDir / TEXT("bf_car_user.obj"),
			ExecDir / TEXT("Content/Art/bf_car_user.obj"),
		};
		for (const FString& Path : Candidates)
		{
			if (IFileManager::Get().FileExists(*Path) && FFileHelper::LoadFileToString(OutText, *Path))
			{
				OutSource = Path;
				return true;
			}
		}
		OutText = BFCarUserObjText();
		OutSource = TEXT("<eingebettet: BFCarUserData.h>");
		return !OutText.IsEmpty();
	}

	// Baut eine ProzeduralMesh-Sektion aus einer OBJ-Gruppe.
	// Karosserie: Fahrzeug-Lokal-Koordinaten (X vorn, Y rechts, Z hoch)
	// relativ zur Modellmitte (BBox-Mitte (0,0,0)). P11-2 Modus 1: Actor =
	// SimPos, daher wird die Karosserie-Geometrie um Shift =
	// CarVisualOffset verschoben (Komponente bleibt auf (0,0,0)); Modus 0:
	// Actor = Sichtmitte, Shift = 0 und das Modell rotiert um seine Mitte.
	// Raeder: um ihr Modell-Achsenmittel zentriert - die Komponente selbst
	// wird auf das (modusabhaengig versetzte) Achsenmittel gelegt und dreht
	// um ihre lokale Querachse Y. UV/Normale kommen aus vt/vn der Datei
	// (Fallback: flaechengerechnete Normale), damit ein Texturmaterial
	// (/Game/Cars/M_BFCarUser) direkt greifen kann.
	bool BuildCarSection(const FCarObjGroup& Group, const TArray<FVector>& AllVerts,
		const TArray<FVector2D>& AllUVs, const TArray<FVector>& AllNormals,
		bool bWheel, const FVector& WheelCenter, const FVector& Shift, const FVector& Scale,
		TArray<FVector>& OutVerts, TArray<int32>& OutIndices,
		TArray<FVector>& OutNormals, TArray<FVector2D>& OutUVs)
	{
		OutVerts.Reset(); OutIndices.Reset(); OutNormals.Reset(); OutUVs.Reset();
		auto Transform = [&](const FVector& V) -> FVector
		{
			if (bWheel) return (V - WheelCenter) * Scale;
			return V * Scale + Shift;
		};
		TMap<int32, int32> LocalIndex; // globaler (0-basiert) -> lokaler Index
		auto Resolve = [&](int32 OneBased, int32& OutLocal) -> bool
		{
			int32 Global = OneBased;
			if (Global < 0) Global = (int32)AllVerts.Num() + Global + 1; // relativ zum bisherigen Stand
			--Global;
			if (Global < 0 || Global >= AllVerts.Num()) return false;
			int32* Found = LocalIndex.Find(Global);
			if (Found) { OutLocal = *Found; return true; }
			const FVector& Src = AllVerts[Global];
			OutLocal = OutVerts.Num();
			LocalIndex.Add(Global, OutLocal);
			OutVerts.Add(Transform(Src));
			OutNormals.Add((Global < (int32)AllNormals.Num()) ? AllNormals[Global] : FVector::ZeroVector);
			OutUVs.Add((Global < (int32)AllUVs.Num()) ? AllUVs[Global] : FVector2D(Src.X / 100.f, Src.Y / 100.f));
			return true;
		};
		for (const TArray<int32>& Face : Group.Faces)
		{
			for (int32 i = 1; i + 1 < Face.Num(); ++i) // Quads als Fan triangulieren
			{
				int32 Tri[3];
				if (!Resolve(Face[0], Tri[0]) || !Resolve(Face[i], Tri[1]) || !Resolve(Face[i + 1], Tri[2])) return false;
				OutIndices.Add(Tri[0]); OutIndices.Add(Tri[1]); OutIndices.Add(Tri[2]);
				// Nur ohne gelieferte Normale flaechengerechnet auffuellen.
				if (OutNormals[Tri[0]].IsNearlyZero() && OutNormals[Tri[1]].IsNearlyZero() && OutNormals[Tri[2]].IsNearlyZero())
				{
					const FVector N = (OutVerts[Tri[1]] - OutVerts[Tri[0]]).Cross(OutVerts[Tri[2]] - OutVerts[Tri[0]]);
					for (int32 k = 0; k < 3; ++k) OutNormals[Tri[k]] += N;
				}
			}
		}
		for (FVector& N : OutNormals)
		{
			N = N.SizeSquared() > 0.f ? N.GetSafeNormal() : FVector(0.f, 0.f, 1.f);
		}
		return OutIndices.Num() >= 3;
	}

	const FCarObjGroup* FindGroup(const TArray<FCarObjGroup>& Groups, const TCHAR* Name)
	{
		for (const FCarObjGroup& G : Groups) if (G.Name == Name) return &G;
		return nullptr;
	}
}

ABFCarActor::ABFCarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);
	// Sichtmodell: ProceduralMesh-Komponenten fuer das Nutzer-Auto (BeginPlay).
	auto MakeProc = [&](const TCHAR* Name) -> UProceduralMeshComponent*
	{
		UProceduralMeshComponent* C = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		return C;
	};
	CarBodyMesh = MakeProc(TEXT("CarBody"));
	WheelFL = MakeProc(TEXT("WheelFL"));
	WheelFR = MakeProc(TEXT("WheelFR"));
	WheelRL = MakeProc(TEXT("WheelRL"));
	WheelRR = MakeProc(TEXT("WheelRR"));
	auto MakePack = [&](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(Root);
		M->SetMobility(EComponentMobility::Movable);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetGenerateOverlapEvents(false);
		M->SetVisibility(false);
		return M;
	};
	PackBody = MakePack(TEXT("PackBody"));
	PackWheels = { MakePack(TEXT("PackWheelFL")), MakePack(TEXT("PackWheelFR")), MakePack(TEXT("PackWheelRL")), MakePack(TEXT("PackWheelRR")) };
	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
	FlameMesh->SetupAttachment(Root);
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh->SetVisibility(false);
	HubFL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubFL"));
	HubFR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubFR"));
	HubRL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubRL"));
	HubRR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubRR"));
	UStaticMeshComponent* Hubs[4] = {HubFL, HubFR, HubRL, HubRR};
	UProceduralMeshComponent* Wheels[4] = {WheelFL, WheelFR, WheelRL, WheelRR};
	for (int32 i = 0; i < 4; ++i)
	{
		Hubs[i]->SetupAttachment(Wheels[i]);
		Hubs[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	NameTag = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameTag"));
	NameTag->SetupAttachment(Root);
	NameTag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NameTag->SetHorizontalAlignment(EHTA_Center);
	NameTag->TextRenderColor = FColor::White;
	NameTag->WorldSize = 34.f;
	// TextRenderComponent liegt in der Y-Z-Ebene (Front +X). Die
	// Verfolgerkamera steht hinter dem Auto (-X) und sahe den Ruecken
	// gespiegelt: Yaw 180 dreht die Platte zur Rueckseite.
	NameTag->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	// Oberhalb des sichtbaren Dachs (Nutzer-Modell: 40,68 ueber der
	// Sichtmitte = Actor-Ursprung) + 8 uu.
	NameTag->SetRelativeLocation(FVector(0, 0, CarVisualRoofZ() + 8.f));
	// P8-Debug (bf.ShowHitbox): erst in BeginPlay mit Mesh/Material
	// versehen, hier nur anlegen + ausblenden. P12g: 12 Kanten je Box
	// (Modi 0/1) bzw. ShapeHullDebugEdgeCount (25) fuer die Huelle (Modus 2).
	const int32 DebugEdgeCapacity = FMath::Max(12 * 3, BFConfig::ShapeHullDebugEdgeCount);
	for (int32 i = 0; i < DebugEdgeCapacity; ++i)
	{
		UStaticMeshComponent* Edge = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebugEdge%d"), i));
		Edge->SetupAttachment(Root);
		Edge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Edge->SetGenerateOverlapEvents(false);
		Edge->SetVisibility(false);
		DebugHitboxEdges.Add(Edge);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* DW = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebugWheel%d"), i));
		DW->SetupAttachment(Root);
		DW->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DW->SetGenerateOverlapEvents(false);
		DW->SetVisibility(false);
		DebugWheels.Add(DW);
	}
	DebugBackendText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DebugBackendText"));
	DebugBackendText->SetupAttachment(Root);
	DebugBackendText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DebugBackendText->SetHorizontalAlignment(EHTA_Center);
	DebugBackendText->TextRenderColor = FColor::Yellow;
	DebugBackendText->WorldSize = 22.f; // kleiner als NameTag, damit kein Ueberlappen
	// Wie NameTag: Front +X, Rueckseite (-X) zur Verfolgerkamera.
	DebugBackendText->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	DebugBackendText->SetVisibility(false);
}

void ABFCarActor::BeginPlay()
{
	Super::BeginPlay();
	// P12: Profil und Hitbox-Modus zuerst (auch auf Clients, idempotent),
	// damit Skalen/CenterZ unten das aktive Profil sehen.
	BFApplyPhysicsProfileFromCommandLine();
	BFApplyHitboxModeFromCommandLine();
	// P11-2: -bf.CarPivot einmal aus der Kommandozeile setzen (auch auf
	// Clients, wo es keinen GameMode gibt); idempotent, loggt nur einmal.
	BFApplyCarPivotFromCommandLine();
	const bool bNewPivot = GetBFCarPivot() != 0;
	const FVector Scale3 = BFConfig::BFCarVisualScaleVectorRuntime();
	const float SX = BFConfig::BFCarVisualScaleXRuntime();
	const float SY = BFConfig::BFCarVisualScaleYRuntime();
	const float SZ = BFConfig::BFCarVisualScaleZRuntime();
	// Engine-PrimitiveMeshes (keine externen Assets): nur noch fuer
	// Debug-Overlays, Naben und Flamme.
	UStaticMesh* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder"));
	UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere"));

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (!Base) Base = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	auto PaintProc = [&](UProceduralMeshComponent* C, FLinearColor Col, float Rough = 0.6f) -> UMaterialInstanceDynamic*
	{
		if (!C || !Base) return nullptr;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		C->SetMaterial(0, D);
		D->SetVectorParameterValue(TEXT("Color"), Col);
		D->SetScalarParameterValue(TEXT("Roughness"), Rough);
		return D;
	};
	auto PaintStatic = [&](UStaticMeshComponent* C, FLinearColor Col, float Rough = 0.6f)
	{
		if (!C || !Base) return;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		C->SetMaterial(0, D);
		D->SetVectorParameterValue(TEXT("Color"), Col);
		D->SetScalarParameterValue(TEXT("Roughness"), Rough);
	};

	FLinearColor TeamCol = Team == 0 ? FLinearColor(0.1f, 0.45f, 1.0f) : FLinearColor(1.0f, 0.55f, 0.08f);
	FLinearColor HubCol = Team == 0 ? FLinearColor(0.4f, 0.8f, 1.6f) : FLinearColor(1.6f, 0.9f, 0.3f);

	// --- Sichtmodell: Nutzer-Auto (bf_car_user.obj, body + 4 Raeder) ---
	// P9-Feedback 11: Actor-Ursprung = Sichtmitte (BFCarVisualOrigin),
	// das Modell ist um die BBox-Mitte (0,0,0) zentriert. Raeder: FL/RL bei
	// Y=-39,24 (links), FR/RR bei Y=+39,24 (rechts, Y=rechts); Vorderachse
	// X=+56,36, Hinterachse -65,22.
	FString ObjText;
	FString ObjSource;
	if (LoadCarObjText(ObjText, ObjSource))
	{
		TArray<FVector> AllVerts;
		TArray<FVector2D> AllUVs;
		TArray<FVector> AllNormals;
		TArray<FCarObjGroup> Groups;
		if (ParseCarObj(ObjText, AllVerts, AllUVs, AllNormals, Groups))
		{
			int32 BodyTris = 0, WheelTris = 0;
			if (const FCarObjGroup* Body = FindGroup(Groups, TEXT("body")))
			{
				TArray<FVector> V; TArray<int32> I; TArray<FVector> N; TArray<FVector2D> UV;
				// Modus 1: Geometrie um CarVisualOffset verschoben (Actor = SimPos).
				const FVector BodyShift = bNewPivot ? BFConfig::BFCarVisualOffset() : FVector::ZeroVector;
				if (BuildCarSection(*Body, AllVerts, AllUVs, AllNormals, false, FVector::ZeroVector, BodyShift, BFConfig::BFCarVisualScaleVectorRuntime(), V, I, N, UV))
				{
					CarBodyMesh->CreateMeshSection(0, V, I, N, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
					BodyTris = I.Num() / 3;
				}
			}
			// Raeder: eigene Komponenten, um ihr Achsenmittel (Modell-Lokal)
			// zentriert, Komponente auf das Achsenmittel (relativ zur Sichtmitte).
			const struct { const TCHAR* GroupName; UProceduralMeshComponent* Mesh; float X, Y; } Wheels[4] = {
				{TEXT("wheel_FL"), WheelFL, BFConfig::CarUserWheelFrontX, -BFConfig::CarUserWheelFrontY},
				{TEXT("wheel_FR"), WheelFR, BFConfig::CarUserWheelFrontX,  BFConfig::CarUserWheelFrontY},
				{TEXT("wheel_RL"), WheelRL, BFConfig::CarUserWheelRearX,  -BFConfig::CarUserWheelRearY},
				{TEXT("wheel_RR"), WheelRR, BFConfig::CarUserWheelRearX,   BFConfig::CarUserWheelRearY},
			};
			for (const auto& WheelDef : Wheels)
			{
				const FCarObjGroup* G = FindGroup(Groups, WheelDef.GroupName);
				if (!WheelDef.Mesh || !G) continue;
				const FVector CenterModel(WheelDef.X, WheelDef.Y, BFConfig::CarUserWheelCenterZ);
				TArray<FVector> V; TArray<int32> I; TArray<FVector> N; TArray<FVector2D> UV;
				if (BuildCarSection(*G, AllVerts, AllUVs, AllNormals, true, CenterModel, FVector::ZeroVector, FVector(SZ, SY, SZ), V, I, N, UV))
				{
					WheelDef.Mesh->CreateMeshSection(0, V, I, N, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
					// Modus 1: Achsenmittel mit CarVisualOffset versetzt (Actor = SimPos).
					WheelDef.Mesh->SetRelativeLocation(VisualChildLocal(CenterModel * Scale3, bNewPivot));
					WheelDef.Mesh->SetRelativeRotation(FRotator::ZeroRotator);
					WheelTris += I.Num() / 3;
				}
			}
			if (BodyTris > 0 && WheelTris > 0)
			{
				// P12d: neues Sichtmodell "Stylized Car" mit gebackenen Texturen
				// (/Game/Cars/M_CarStylized + T_StylizedBody/WheelsLeft/WheelsRight);
				// sonst alter Texturpfad /Game/Cars/M_BFCarUser oder Vollfarbe.
				UMaterialInterface* Styled = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cars/M_CarStylized"));
				UMaterialInterface* Textured = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cars/M_BFCarUser"));
				if (CarBodyMesh && Styled)
				{
					auto MakeStyled = [&](UTexture* InTex) -> UMaterialInstanceDynamic*
					{
						UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Styled, this);
						if (D && InTex) D->SetTextureParameterValue(TEXT("Tex"), InTex);
						if (D)
						{
							D->SetVectorParameterValue(TEXT("Tint"), FLinearColor::White);
							// Unlit mit fester EV100=1,5-Belichtung: Faktor ~3 fuer originale Lackfarben.
							D->SetScalarParameterValue(TEXT("Brightness"), 3.0f);
						}
						return D;
					};
					UTexture* BodyTex = LoadObject<UTexture>(nullptr, TEXT("/Game/Cars/Textures/T_StylizedBody"));
					UTexture* LeftTex = LoadObject<UTexture>(nullptr, TEXT("/Game/Cars/Textures/T_StylizedWheelsLeft"));
					UTexture* RightTex = LoadObject<UTexture>(nullptr, TEXT("/Game/Cars/Textures/T_StylizedWheelsRight"));
					bStylizedMaterial = true;
					bBodyUsesTextureMaterial = true;
					CarBodyMaterial = MakeStyled(BodyTex);
					CarBodyMesh->SetMaterial(0, CarBodyMaterial);
					if (UMaterialInstanceDynamic* ML = MakeStyled(LeftTex))
					{
						if (WheelFL) WheelFL->SetMaterial(0, ML);
						if (WheelRL) WheelRL->SetMaterial(0, ML);
					}
					if (UMaterialInstanceDynamic* MR = MakeStyled(RightTex))
					{
						if (WheelFR) WheelFR->SetMaterial(0, MR);
						if (WheelRR) WheelRR->SetMaterial(0, MR);
					}
					UE_LOG(LogTemp, Log, TEXT("P12d: Stylized-Car Texturmaterial /Game/Cars/M_CarStylized aktiv (Body/Left/Right: %d/%d/%d)"),
						BodyTex ? 1 : 0, LeftTex ? 1 : 0, RightTex ? 1 : 0);
				}
				else if (CarBodyMesh && Textured)
				{
					bStylizedMaterial = false;
					bBodyUsesTextureMaterial = true;
					CarBodyMaterial = UMaterialInstanceDynamic::Create(Textured, this);
					CarBodyMesh->SetMaterial(0, CarBodyMaterial);
					CarBodyMaterial->SetVectorParameterValue(TEXT("Tint"), TeamCol);
					CarBodyMaterial->SetVectorParameterValue(TEXT("Color"), TeamCol);
					UE_LOG(LogTemp, Log, TEXT("P9-Fahrtest 9: Nutzer-Auto Texturmaterial /Game/Cars/M_BFCarUser aktiv (Tint)"));
				}
				else
				{
					bStylizedMaterial = false;
					bBodyUsesTextureMaterial = false;
					CarBodyMaterial = PaintProc(CarBodyMesh, TeamCol, 0.45f);
					UE_LOG(LogTemp, Log, TEXT("P9-Fahrtest 9: Nutzer-Auto ohne Texturmaterial (/Game/Cars/M_CarStylized und M_BFCarUser nicht gefunden) - Vollfarben-Fallback, Karosserie Teamfarbe"));
				}
				if (!bStylizedMaterial)
				{
					for (UProceduralMeshComponent* W : {WheelFL, WheelFR, WheelRL, WheelRR})
						PaintProc(W, FLinearColor(0.05f, 0.05f, 0.06f), 0.9f);
				}
				UE_LOG(LogTemp, Log, TEXT("P9-Fahrtest 9: Nutzer-Auto geladen aus %s: body=%d Dreiecke, Raeder=%d, CarVisualScale=%.2f, CarVisualCenterX=%.2f, CarVisualCenterY=%.2f, CarVisualCenterZ=%.2f, CarVisualHeightScale=%.2f, SichtSkalen=%.3f/%.3f/%.3f"),
					*ObjSource, BodyTris, WheelTris, BFConfig::BFCarVisualScaleRuntime(), BFConfig::CarVisualCenterX, BFConfig::CarVisualCenterY, BFConfig::BFCarVisualCenterZRuntime(), BFConfig::CarVisualHeightScale, SX, SY, SZ);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("P9-Fahrtest 9: Nutzer-Auto unvollstaendig (body=%d, Raeder=%d) aus %s - Sichtmodell bleibt leer"),
					BodyTris, WheelTris, *ObjSource);
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("P9-Fahrtest 9: bf_car_user.obj nicht lesbar aus %s - Sichtmodell bleibt leer"), *ObjSource);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("P9-Fahrtest 9: bf_car_user.obj nicht gefunden und keine eingebettete Kopie - Sichtmodell bleibt leer"));
	}

	// Naben (quadratische Querschnittsflaeche macht die Spin-Rotation sichtbar)
	if (Box)
	{
		for (UStaticMeshComponent* H : {HubFL, HubFR, HubRL, HubRR})
		{
			H->SetStaticMesh(Box);
			H->SetRelativeLocation(FVector::ZeroVector);
			H->SetRelativeScale3D(FVector(9.f * SZ / 100.f, 16.f * SY / 100.f, 9.f * SZ / 100.f));
			PaintStatic(H, HubCol, 0.3f);
			if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(H->GetMaterial(0))) HubMaterials.Add(D);
		}
	}
	// Boost-Flamme (nur Darstellung) hinter dem Nutzer-Modell (Heck X=-95).
	// Modell-Lokal (-102, 0, -12-CarVisualCenterZ); Modus 1 mit
	// CarVisualOffset versetzt (Actor = SimPos).
	if (Sph)
	{
		FlameMesh->SetStaticMesh(Sph);
		FlameMesh->SetRelativeLocation(VisualChildLocal(FVector(-102.f * SX, 0.f, -12.f * SZ - BFConfig::BFCarVisualCenterZRuntime()), bNewPivot));
		FlameMesh->SetRelativeScale3D(FVector(1.2f, 0.5f, 0.5f) * SZ);
		PaintStatic(FlameMesh, FLinearColor(2.6f, 1.2f, 0.25f), 0.35f);
	}
	// P8-Debug-Komponenten: Kanten = Box-Mesh, Raeder = Zylinder wie die
	// echten (unskaliert, echte Physikmassen - s. UpdateCarDebug).
	if (Box && Cyl)
	{
		for (UStaticMeshComponent* Edge : DebugHitboxEdges)
		{
			Edge->SetStaticMesh(Box);
			BFPaintDebugMesh(Edge, FLinearColor(1.f, 1.f, 0.f));
		}
		for (UStaticMeshComponent* DW : DebugWheels)
		{
			DW->SetStaticMesh(Cyl);
			DW->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
			BFPaintDebugMesh(DW, FLinearColor(0.f, 1.f, 1.f));
		}
	}
	if (!PlayerNameText.IsEmpty()) NameTag->SetText(FText::FromString(PlayerNameText));
	// Issue #3: Namensschild-Groesse aus den Einstellungen (Standard 1,5x).
	if (NameTag) NameTag->SetWorldSize(BFNameTagWorldSize(G_BFSettings.NameTagScale));
	ApplyVisualChildOffsets(bNewPivot);
	SetTeamVisual(Team);
	ApplyCarModel();
}

void ABFCarActor::ApplyVisualChildOffsets(bool bNewPivot)
{
	// NameTag: 8 uu ueber dem sichtbaren Dach (Modell-Lokal +40,68).
	if (NameTag) NameTag->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f), bNewPivot));
	// DebugBackendText: ueber dem Namensschild; Abstand folgt dessen Groesse
	// (Issue #3), damit die beiden Texte auch bei grossem Schild nicht ueberlappen.
	const float TagSpacing = BFNameTagWorldSize(G_BFSettings.NameTagScale);
	if (DebugBackendText) DebugBackendText->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f + TagSpacing), bNewPivot));
}

// Issue #3: Namensschild-Groesse aus den Einstellungen uebernehmen (beim Spawn
// und sofort nach Aenderung im Einstellungsmenue).
void ABFCarActor::ApplyNameTagStyle()
{
	if (!NameTag) return;
	NameTag->SetWorldSize(BFNameTagWorldSize(G_BFSettings.NameTagScale));
	ApplyVisualChildOffsets(GetBFCarPivot() != 0);
}

FVector ABFCarActor::GetDisplayedSimPos() const
{
	// Umkehrung von BFCarActorOrigin: Modus 1 Actor = angezeigte SimPos
	// (Versatz tragen die Kinder); Modus 0 Actor = SimPos + (0,0,27,76)
	// in Welt-Hochachse.
	return GetBFCarPivot() != 0
		? GetActorLocation()
		: GetActorLocation() - FVector(0.f, 0.f, BFConfig::BFCarVisualCenterZRuntime());
}

FVector ABFCarActor::GetOrbitCenter() const
{
	return BFConfig::BFCameraOrbitCenter(GetDisplayedSimPos());
}

void ABFCarActor::OnRep_CarModel()
{
	ApplyCarModel();
}

void ABFCarActor::SetPreviewModel(int32 Model)
{
	// Issue #4 Garage: wechselt das Sichtmodell ohne Physik/Netz (nur Anzeige).
	// Namensschild und Debug-Anzeigen gehoeren nicht in die Vorschau.
	if (NameTag) { NameTag->SetText(FText::GetEmpty()); NameTag->SetVisibility(false); }
	if (DebugBackendText) DebugBackendText->SetVisibility(false);
	if (FlameMesh) FlameMesh->SetVisibility(false);
	CarModel = BFClampCarModel(Model);
	ApplyCarModel();
}

void ABFCarActor::ApplyCarModel()
{
	// Vor BeginPlay ist nichts zu tun: BeginPlay ruft am Ende selbst auf.
	if (!HasActorBegunPlay() && !IsActorBeginningPlay()) return;
	// Index 0 (Standard) nutzt dasselbe PBR-Paket; das alte ProceduralMesh aus
	// BeginPlay bleibt nur Rueckfall, falls dessen Assets fehlen.
	const FBFCarModel* Model = BFGetVisualCarModel(CarModel);
	auto ShowFallback = [&]()
	{
		// Issue #4 Garage: nach einem Katalogauto wieder das Standard-Auto
		// zeigen (ProceduralMesh war ausgeblendet, Katalogteile an).
		if (bUsesPackModel)
		{
			bUsesPackModel = false;
			if (PackBody) PackBody->SetVisibility(false);
			for (UStaticMeshComponent* W : PackWheels) if (W) W->SetVisibility(false);
			for (UProceduralMeshComponent* P : {CarBodyMesh, WheelFL, WheelFR, WheelRL, WheelRR})
				if (P) P->SetVisibility(true, true); // inkl. Naben
			const bool bNewPivot = GetBFCarPivot() != 0;
			if (NameTag) NameTag->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f), bNewPivot));
			if (FlameMesh)
			{
				const float SX = BFConfig::BFCarVisualScaleXRuntime();
				const float SZ = BFConfig::BFCarVisualScaleZRuntime();
				FlameMesh->SetRelativeLocation(VisualChildLocal(FVector(-102.f * SX, 0.f, -12.f * SZ - BFConfig::BFCarVisualCenterZRuntime()), bNewPivot));
			}
		}
	};
	const TCHAR* TeamName = Team == 0 ? TEXT("blue") : TEXT("orange");
	auto Load = [&](const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Cars/Pack/%s/%s.%s"), Model->Id, *Name, *Name);
	};
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, *Load(FString::Printf(TEXT("SM_%s_body"), Model->Id)));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, *Load(FString::Printf(TEXT("MI_%s_%s"), Model->Id, TeamName)));
	static const TCHAR* WheelNames[4] = { TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR") };
	UStaticMesh* Wheels[4] = {};
	bool bComplete = Body && Paint;
	for (int32 i = 0; i < 4; ++i)
	{
		Wheels[i] = LoadObject<UStaticMesh>(nullptr, *Load(FString::Printf(TEXT("SM_%s_wheel_%s"), Model->Id, WheelNames[i])));
		bComplete &= Wheels[i] != nullptr;
	}
	if (!bComplete)
	{
		UE_LOG(LogTemp, Error, TEXT("Auto %s unvollstaendig - Rueckfall-Auto bleibt sichtbar"), Model->Id);
		ShowFallback();
		return;
	}
	bUsesPackModel = true;
	for (UProceduralMeshComponent* P : {CarBodyMesh, WheelFL, WheelFR, WheelRL, WheelRR})
		if (P) P->SetVisibility(false, true); // inkl. Naben
	// Katalogmasse gelten fuer rl_nah; custom skaliert wie das Standard-Auto.
	const float S = BFConfig::BFCarFitHitboxActive() ? 1.f : BFConfig::BFCarVisualScaleRuntime() / 0.7f;
	const bool bNewPivot = GetBFCarPivot() != 0;
	const FVector Shift = bNewPivot ? FVector::ZeroVector : FVector(0.f, 0.f, -BFConfig::BFCarVisualCenterZRuntime());
	const FVector Base = FVector(BFConfig::OctaneHitboxOffsetX, 0.f, BFConfig::OctaneFloorZ) + Shift;
	PackBody->SetStaticMesh(Body);
	PackBody->SetMaterial(0, Paint);
	PackBody->SetRelativeLocation(Base);
	PackBody->SetRelativeScale3D(FVector(S));
	PackBody->SetVisibility(true);
	for (int32 i = 0; i < 4; ++i)
	{
		PackWheels[i]->SetStaticMesh(Wheels[i]);
		PackWheels[i]->SetMaterial(0, Paint);
		PackWheels[i]->SetRelativeLocation(Base + FVector(Model->WheelX[i], Model->WheelY[i], Model->WheelZ[i]) * S);
		PackWheels[i]->SetRelativeScale3D(FVector(S));
		PackWheels[i]->SetVisibility(true);
	}
	const float RoofZ = BFConfig::OctaneFloorZ + Model->RoofZ * S;
	if (NameTag) NameTag->SetRelativeLocation(Shift + FVector(BFConfig::OctaneHitboxOffsetX, 0.f, RoofZ + 8.f));
	if (FlameMesh) FlameMesh->SetRelativeLocation(Base + FVector(-72.f, 0.f, 20.f) * S);
	UE_LOG(LogTemp, Log, TEXT("Auto geladen: %s (Slot %d, Team %d)"), Model->Id, Slot, Team);
}

void ABFCarActor::OnRep_Team()
{
	SetTeamVisual(Team);
}

void ABFCarActor::SetTeamVisual(int32 InTeam)
{
	Team = InTeam;
	if (NameTag) NameTag->TextRenderColor = InTeam == 0 ? FColor(80, 160, 255) : FColor(255, 150, 40);
	if (bUsesPackModel) ApplyCarModel(); // Team-Textur
	const FLinearColor TeamCol = InTeam == 0 ? FLinearColor(0.1f, 0.45f, 1.0f) : FLinearColor(1.0f, 0.55f, 0.08f);
	const FLinearColor HubCol = InTeam == 0 ? FLinearColor(0.4f, 0.8f, 1.6f) : FLinearColor(1.6f, 0.9f, 0.3f);
	// Teamfarbe auch nach BeginPlay noch setzen (SpawnActor ruft BeginPlay
	// ggf. vor der Team-Zuweisung auf; repliziertes Team landet hier).
	if (CarBodyMaterial)
	{
		if (bStylizedMaterial)
		{
			// P12d: gebackene Lackierung bleibt unveraendert (Teamfarbe am NameTag).
			CarBodyMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor::White);
		}
		else
		{
			// Texturmaterial: Teamfarbe als Tint ueber diffuse.jpg (Blau = geliefert,
			// Orange = gehue-shiftete Variante). Vollfarben-Fallback: "Color".
			CarBodyMaterial->SetVectorParameterValue(bBodyUsesTextureMaterial ? TEXT("Tint") : TEXT("Color"), TeamCol);
			CarBodyMaterial->SetVectorParameterValue(TEXT("Color"), TeamCol);
		}
	}
	for (UMaterialInstanceDynamic* HubMat : HubMaterials)
		if (HubMat) HubMat->SetVectorParameterValue(TEXT("Color"), HubCol);
}

void ABFCarActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFCarActor, Slot);
	DOREPLIFETIME(ABFCarActor, Team);
	DOREPLIFETIME(ABFCarActor, CarModel);
	DOREPLIFETIME(ABFCarActor, SimPos);
	DOREPLIFETIME(ABFCarActor, SimVel);
	DOREPLIFETIME(ABFCarActor, SimRot);
	DOREPLIFETIME(ABFCarActor, SimAngVel);
	DOREPLIFETIME(ABFCarActor, SimBoost);
	DOREPLIFETIME(ABFCarActor, bSimActive);
	DOREPLIFETIME(ABFCarActor, bSimGrounded);
	DOREPLIFETIME(ABFCarActor, bSimSupersonic);
	DOREPLIFETIME(ABFCarActor, bSimBoosting);
	DOREPLIFETIME(ABFCarActor, SimRespawnTimer);
}

void ABFCarActor::SetSimState(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel, float Boost, bool Active, bool Grounded, bool Supersonic, bool Boosting, float RespawnTimer)
{
	SimPos = Pos; SimVel = Vel;
	SimRot = Rot; SimAngVel = AngVel;
	SimBoost = Boost; bSimActive = Active; bSimGrounded = Grounded;
	bSimSupersonic = Supersonic; bSimBoosting = Boosting; SimRespawnTimer = RespawnTimer;
	if (GetNetMode() == NM_DedicatedServer) return;
	// Nur merken; die Anzeige setzt ABFGameMode::Tick je Bild per
	// ApplyRenderAlpha (auf Clients glaettet Tick).
	RenderInterp.Push(Pos, Rot, BFConfig::CarRenderSnapDistance);
}

void ABFCarActor::ApplyRenderAlpha(float Alpha)
{
	if (!RenderInterp.bValid) return;
	// P11-2: Modus 1 Actor-Ursprung = interpolierte SimPos (Kinder mit
	// CarVisualOffset), Modus 0 Sichtmitte in Welt-Hochachse.
	SetActorLocationAndRotation(BFConfig::BFCarActorOrigin(RenderInterp.Position(Alpha), GetBFCarPivot() != 0), RenderInterp.Rotation(Alpha));
}

void ABFCarActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_Client)
	{
		// Sanfte Interpolation zu repliziertem Zustand (kein Lockstep):
		// Position linear, Orientierung per Slerp auf die replizierte SimRot.
		// Ziel ist der modusabhaengige Actor-Ursprung (P11-2: Modus 1
		// SimPos, Modus 0 Sichtmitte).
		float Alpha = 1.f - FMath::Exp(-14.f * DeltaSeconds);
		const FVector Target = BFConfig::BFCarActorOrigin(SimPos, GetBFCarPivot() != 0);
		SetActorLocation(FMath::Lerp(GetActorLocation(), Target, Alpha));
		SetActorRotation(FRotator(FQuat::Slerp(GetActorTransform().GetRotation(), SimRot, Alpha)));
	}
	SetActorHiddenInGame(!bSimActive);
	// Boost-Flamme (nur Darstellung)
	if (FlameMesh)
	{
		bool bShow = bSimActive && bSimBoosting;
		if (FlameMesh->IsVisible() != bShow) FlameMesh->SetVisibility(bShow);
		if (bShow && GetWorld())
			FlameMesh->SetRelativeScale3D(FVector(1.1f + 0.3f * FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 22.f)), 0.5f, 0.5f) * BFConfig::BFCarVisualScaleZRuntime());
	}
	// Rollen der Raeder bei Bewegung (nur Darstellung): Achse Y, Vorzeichen vorwaerts
	if (WheelFL && bSimActive)
	{
		// Vorwaerts-Geschwindigkeit entlang der lokalen X-Achse (aus SimRot).
		// Die Radrotation selbst erfolgt um die lokale Querachse Y.
		const FVector FwdDir = SimRot.RotateVector(FVector(1.f, 0.f, 0.f));
		const float Vf = SimVel.Dot(FwdDir);
		// Pro Achse mit dem sichtbaren (mit CarVisualScale skalierten)
		// Radius drehen, Vorzeichen "+": Rollbedingung V - omega_y * R = 0
		// -> omega_y = V/R > 0 bei Vorwaertsfahrt (+X). Die Raeder sind
		// um ihr Achsenmittel zentriert, daher dreht die Rotation um die
		// lokale Y-Achse sie in der Rollrichtung; die Naben als Kinder
		// drehen mit.
		const float SZ = BFConfig::BFCarVisualScaleZRuntime();
		// Sicht-Raeder Nutzer-Modell: alle vier gleich (s. CarUserWheelRadius).
		WheelSpinRadFront = FMath::Fmod(WheelSpinRadFront + (Vf * DeltaSeconds / (BFConfig::CarUserWheelRadius * SZ)), 2.f * PI);
		WheelSpinRadRear = FMath::Fmod(WheelSpinRadRear + (Vf * DeltaSeconds / (BFConfig::CarUserWheelRadius * SZ)), 2.f * PI);
		auto ApplySpin = [&](UProceduralMeshComponent* W, float SpinRad)
		{
			if (W) W->SetRelativeRotation(FQuat(FVector(0.f, 1.f, 0.f), SpinRad));
		};
		ApplySpin(WheelFL, WheelSpinRadFront);
		ApplySpin(WheelFR, WheelSpinRadFront);
		ApplySpin(WheelRL, WheelSpinRadRear);
		ApplySpin(WheelRR, WheelSpinRadRear);
	}
	const FBFCarModel* PackModel = bUsesPackModel ? BFGetVisualCarModel(CarModel) : nullptr;
	if (PackModel && bSimActive)
	{
		const float Vf = SimVel.Dot(SimRot.RotateVector(FVector(1.f, 0.f, 0.f)));
		PackSpinRad = FMath::Fmod(PackSpinRad + Vf * DeltaSeconds / (PackModel->WheelRadius * PackBody->GetRelativeScale3D().Z), 2.f * PI);
		for (UStaticMeshComponent* W : PackWheels) W->SetRelativeRotation(FQuat(FVector(0.f, 1.f, 0.f), PackSpinRad));
	}
	// P8: Hitbox-/Rad-Debug als sichtbare Komponenten (Sichtbarkeit +
	// Box-Geometrie je Backend pro Tick).
	UpdateCarDebug();
}

void ABFCarActor::UpdateCarDebug()
{
	const bool bShow = BFShowHitboxEnabled() && bSimActive && GetNetMode() != NM_DedicatedServer;
	for (UStaticMeshComponent* Edge : DebugHitboxEdges)
	{
		if (Edge && Edge->IsVisible() != bShow) Edge->SetVisibility(bShow);
	}
	for (UStaticMeshComponent* DW : DebugWheels)
	{
		if (DW && DW->IsVisible() != bShow) DW->SetVisibility(bShow);
	}
	if (bShow)
	{
		static bool bLoggedDebugShow = false;
		if (!bLoggedDebugShow)
		{
			bLoggedDebugShow = true;
			UE_LOG(LogTemp, Log, TEXT("P8-Debug: ShowHitbox aktiv (Slot %d, %d Kanten, %d Raeder, Kante0 sichtbar=%d, Backend=%s)"),
				Slot, DebugHitboxEdges.Num(), DebugWheels.Num(),
				(DebugHitboxEdges.Num() > 0 && DebugHitboxEdges[0]) ? DebugHitboxEdges[0]->IsVisible() : 0,
				GetBFPhysicsBackend() == EBFPhysBackend::RocketSim ? TEXT("rocketsim") : TEXT("legacy"));
		}
	}
	if (!bShow)
	{
		if (DebugBackendText && DebugBackendText->IsVisible()) DebugBackendText->SetVisibility(false);
		return;
	}
	// Aktive Kollisionsform in Fahrzeug-Lokal-Koordinaten (Actor = Pos):
	// RocketSim Modus 2 (P12g, rl_nah-Standard) = formnahe konvexe Huelle
	// aus BFConfig::BFGetShapeHullProfile, Modus 1 (P11-3, custom) =
	// Sichtmodell-passende Box 209x116,6x57,1, Modus 0 = versetzte
	// Octane-Box, Legacy = 118x84x36 um Pos. Raeder unten bleiben Octane.
	const bool bRocketSim = GetBFPhysicsBackend() == EBFPhysBackend::RocketSim;
	const int32 HitboxMode = GetBFHitboxMode();
	const bool bVisualHitbox = bRocketSim && HitboxMode == 1;
	const bool bShapeHitbox = bRocketSim && HitboxMode == 2;
	const float T = 2.5f; // Kantenbalken-Dicke (uu)
	struct EdgeDef { FVector A; FVector B; };
	constexpr int32 MaxEdges = 36;
	EdgeDef Edges[MaxEdges];
	int32 EdgeCount = 0;
	// Debug-Overlays sind in echten SimPos-Koordinaten definiert (Hitbox um
	// den Physik-Ursprung). Modus 1/2 (P11-2): Actor = SimPos, daher direkt
	// die echten lokalen Werte ohne Ausgleich. Modus 0: Actor = Sichtmitte
	// SimPos + (0,0,CarVisualCenterZ) in der Welt-Hochachse, die
	// Actor-Rotation ist die angezeigte (interpolierte) SimRot; Welt =
	// ActorLoc + Rot * Local soll SimPos + Rot * HitboxLokal sein ->
	// Local = HitboxLokal - Rot^-1 * (0,0,CarVisualCenterZ). So liegen
	// die Kanten/Raeder auch bei Pitch/Roll exakt auf der Physik-Hitbox.
	const bool bNewPivot = GetBFCarPivot() != 0;
	const FVector DebugOffset = bNewPivot
		? FVector::ZeroVector
		: -GetActorQuat().UnrotateVector(FVector(0.f, 0.f, BFConfig::BFCarVisualCenterZRuntime()));
	if (bShapeHitbox)
	{
		// Huelle: Seitenketten links/rechts plus Querrippen an jedem Profilpunkt.
		constexpr int32 N = BFConfig::ShapeHullPointCount;
		FVector V[BFConfig::ShapeHullVertexCount];
		BFConfig::BFGetShapeHullVertices(V);
		for (int32 i = 0; i + 1 < N; ++i)
		{
			Edges[EdgeCount++] = { V[2 * i], V[2 * (i + 1)] };
			Edges[EdgeCount++] = { V[2 * i + 1], V[2 * (i + 1) + 1] };
		}
		for (int32 i = 0; i < N; ++i)
		{
			Edges[EdgeCount++] = { V[2 * i], V[2 * i + 1] };
		}
	}
	else
	{
		const FVector Min = bVisualHitbox
			? FVector(BFConfig::VisualHitboxMinX, -BFConfig::VisualHitboxHalfWidth, BFConfig::VisualHitboxMinZ)
			: bRocketSim
				? FVector(BFConfig::OctaneHitboxMinX, -BFConfig::OctaneHitboxHalfWidth, BFConfig::OctaneHitboxMinZ)
				: FVector(-BFConfig::CarLength * 0.5f, -BFConfig::CarWidth * 0.5f, -BFConfig::CarHeight * 0.5f);
		const FVector Max = bVisualHitbox
			? FVector(BFConfig::VisualHitboxMaxX, BFConfig::VisualHitboxHalfWidth, BFConfig::VisualHitboxMaxZ)
			: bRocketSim
				? FVector(BFConfig::OctaneHitboxMaxX, BFConfig::OctaneHitboxHalfWidth, BFConfig::OctaneHitboxMaxZ)
				: FVector(BFConfig::CarLength * 0.5f, BFConfig::CarWidth * 0.5f, BFConfig::CarHeight * 0.5f);
		for (int32 iz = 0; iz < 2; ++iz)
		{
			for (int32 iy = 0; iy < 2; ++iy)
			{
				const float Y = iy ? Max.Y : Min.Y;
				const float Z = iz ? Max.Z : Min.Z;
				Edges[EdgeCount++] = { FVector(Min.X, Y, Z), FVector(Max.X, Y, Z) }; // X-Kanten
			}
		}
		for (int32 iz = 0; iz < 2; ++iz)
		{
			for (int32 ix = 0; ix < 2; ++ix)
			{
				const float X = ix ? Max.X : Min.X;
				const float Z = iz ? Max.Z : Min.Z;
				Edges[EdgeCount++] = { FVector(X, Min.Y, Z), FVector(X, Max.Y, Z) }; // Y-Kanten
			}
		}
		for (int32 iy = 0; iy < 2; ++iy)
		{
			for (int32 ix = 0; ix < 2; ++ix)
			{
				const float X = ix ? Max.X : Min.X;
				const float Y = iy ? Max.Y : Min.Y;
				Edges[EdgeCount++] = { FVector(X, Y, Min.Z), FVector(X, Y, Max.Z) }; // Z-Kanten
			}
		}
	}
	for (int32 i = 0; i < EdgeCount && i < DebugHitboxEdges.Num(); ++i)
	{
		UStaticMeshComponent* Edge = DebugHitboxEdges[i];
		if (!Edge) continue;
		const FVector Delta = Edges[i].B - Edges[i].A;
		const float Len = Delta.Size();
		if (Len < 1e-3f) continue;
		Edge->SetRelativeLocation((Edges[i].A + Edges[i].B) * 0.5f + DebugOffset);
		Edge->SetRelativeRotation(FRotationMatrix::MakeFromX(Delta / Len).ToQuat());
		Edge->SetRelativeScale3D(FVector(Len / 100.f, T / 100.f, T / 100.f));
	}
	// Nicht genutzte Kanten (andere Hitbox-Modi) ausblenden.
	for (int32 i = EdgeCount; i < DebugHitboxEdges.Num(); ++i)
	{
		if (UStaticMeshComponent* Edge = DebugHitboxEdges[i])
		{
			if (Edge->IsVisible()) Edge->SetVisibility(false);
		}
	}
	// Vier Octane-Raeder (Sichtmodell, unabhaengig vom Backend), 3 uu
	// breiter als die echten Raeder, damit sie als Debug-Rahmen lesbar sind.
	const struct { float X, Y, Radius; } Wheels[4] = {
		{ BFConfig::OctaneWheelFrontX,  BFConfig::OctaneWheelFrontY, BFConfig::OctaneWheelFrontRadius },
		{ BFConfig::OctaneWheelFrontX, -BFConfig::OctaneWheelFrontY, BFConfig::OctaneWheelFrontRadius },
		{ BFConfig::OctaneWheelRearX,   BFConfig::OctaneWheelRearY,  BFConfig::OctaneWheelRearRadius },
		{ BFConfig::OctaneWheelRearX,  -BFConfig::OctaneWheelRearY,  BFConfig::OctaneWheelRearRadius },
	};
	for (int32 i = 0; i < DebugWheels.Num() && i < 4; ++i)
	{
		DebugWheels[i]->SetRelativeLocation(FVector(Wheels[i].X, Wheels[i].Y, Wheels[i].Radius + BFConfig::OctaneFloorZ) + DebugOffset);
		DebugWheels[i]->SetRelativeScale3D(FVector(Wheels[i].Radius / 50.f, Wheels[i].Radius / 50.f, (BFConfig::OctaneWheelWidth + 3.f) / 100.f));
	}
	// Backend nur am Slot-0-Auto (sonst Wiederholung).
	if (DebugBackendText)
	{
		const bool bSlot0 = Slot == 0;
		if (DebugBackendText->IsVisible() != bSlot0) DebugBackendText->SetVisibility(bSlot0);
		if (bSlot0)
		{
			DebugBackendText->SetText(FText::FromString(FString::Printf(TEXT("Backend: %s"), bRocketSim ? TEXT("rocketsim") : TEXT("legacy"))));
			// 34 uu ueber dem NameTag (sichtbares Dach + 8, relativ zur
			// Modellmitte) - kein Ueberlappen. Debug-Text folgt dem
			// sichtbaren Dach, die Hitbox-Geometrie oben bleibt in echten Maessen.
			DebugBackendText->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f + 34.f), bNewPivot));
		}
	}
}
