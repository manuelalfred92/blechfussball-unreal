#include "BFBallActor.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "BFConfig.h"
#include "BFDebug.h"
#include "BFPhysics.h"
#include "BFBallUserData.h"

namespace
{
	struct FBallObjGroup
	{
		FString Name;
		TArray<TArray<int32>> Faces;
	};

	// Liest das konvertierte Ball-OBJ (gruppenweise v/vt/vn in gleicher
	// Reihenfolge; Faces als v/vt/vn-Tripel).
	bool ParseBallObj(const FString& Text, TArray<FVector>& OutVerts,
		TArray<FVector2D>& OutUVs, TArray<FVector>& OutNormals,
		TArray<FBallObjGroup>& OutGroups)
	{
		OutVerts.Reset(); OutUVs.Reset(); OutNormals.Reset(); OutGroups.Reset();
		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), false);
		FBallObjGroup* Current = nullptr;
		for (const FString& RawLine : Lines)
		{
			FString Line = RawLine.TrimStartAndEnd();
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
			TArray<FString> Tok;
			Line.ParseIntoArrayWS(Tok, nullptr, true);
			if (Tok.Num() < 2) continue;
			if (Tok[0] == TEXT("g") && Tok.Num() >= 2)
			{
				OutGroups.Add(FBallObjGroup());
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
					const int32 Slash = Tok[i].Find(TEXT("/"), ESearchCase::IgnoreCase);
					const FString Head = Slash >= 0 ? Tok[i].Left(Slash) : Tok[i];
					const int32 Idx = FCString::Atoi(*Head);
					if (Idx != 0) Face.Add(Idx);
				}
				if (Face.Num() >= 3) Current->Faces.Add(Face);
			}
		}
		return OutVerts.Num() > 0 && !OutGroups.IsEmpty();
	}

	bool LoadBallObjText(FString& OutText, FString& OutSource)
	{
		const FString ExecDir = FPaths::GetPath(FPlatformProcess::ExecutablePath());
		const TArray<FString> Candidates = {
			FPaths::ProjectDir() / TEXT("tools/art/out/bf_ball_user.obj"),
			FPaths::ProjectContentDir() / TEXT("Art/bf_ball_user.obj"),
			ExecDir / TEXT("bf_ball_user.obj"),
			ExecDir / TEXT("Content/Art/bf_ball_user.obj"),
		};
		for (const FString& Path : Candidates)
		{
			if (IFileManager::Get().FileExists(*Path) && FFileHelper::LoadFileToString(OutText, *Path))
			{
				OutSource = Path;
				return true;
			}
		}
		OutText = BFBallUserObjText();
		OutSource = TEXT("<eingebettet: BFBallUserData.h>");
		return !OutText.IsEmpty();
	}

	bool BuildBallSection(const FBallObjGroup& Group, const TArray<FVector>& AllVerts,
		const TArray<FVector2D>& AllUVs, const TArray<FVector>& AllNormals,
		TArray<FVector>& OutVerts, TArray<int32>& OutIndices,
		TArray<FVector>& OutNormals, TArray<FVector2D>& OutUVs)
	{
		OutVerts.Reset(); OutIndices.Reset(); OutNormals.Reset(); OutUVs.Reset();
		TMap<int32, int32> LocalIndex;
		auto Resolve = [&](int32 OneBased, int32& OutLocal) -> bool
		{
			int32 Global = OneBased - 1;
			if (Global < 0 || Global >= AllVerts.Num()) return false;
			int32* Found = LocalIndex.Find(Global);
			if (Found) { OutLocal = *Found; return true; }
			const FVector& Src = AllVerts[Global];
			OutLocal = OutVerts.Num();
			LocalIndex.Add(Global, OutLocal);
			OutVerts.Add(Src);
			OutNormals.Add((Global < (int32)AllNormals.Num()) ? AllNormals[Global] : FVector::ZeroVector);
			OutUVs.Add((Global < (int32)AllUVs.Num()) ? AllUVs[Global] : FVector2D(Src.X / 100.f, Src.Y / 100.f));
			return true;
		};
		for (const TArray<int32>& Face : Group.Faces)
		{
			for (int32 i = 1; i + 1 < Face.Num(); ++i)
			{
				int32 Tri[3];
				if (!Resolve(Face[0], Tri[0]) || !Resolve(Face[i], Tri[1]) || !Resolve(Face[i + 1], Tri[2])) return false;
				OutIndices.Add(Tri[0]); OutIndices.Add(Tri[1]); OutIndices.Add(Tri[2]);
				if (OutNormals[Tri[0]].IsNearlyZero() && OutNormals[Tri[1]].IsNearlyZero() && OutNormals[Tri[2]].IsNearlyZero())
				{
					const FVector N = (OutVerts[Tri[1]] - OutVerts[Tri[0]]).Cross(OutVerts[Tri[2]] - OutVerts[Tri[0]]);
					for (int32 k = 0; k < 3; ++k) OutNormals[Tri[k]] += N;
				}
			}
		}
		for (FVector& N : OutNormals)
		{
			N = N.SizeSquared() > 0.f ? N.GetSafeNormal() : FVector::ZeroVector;
		}
		return OutIndices.Num() >= 3;
	}

	const FBallObjGroup* FindBallGroup(const TArray<FBallObjGroup>& Groups, const TCHAR* Name)
	{
		for (const FBallObjGroup& G : Groups) if (G.Name == Name) return &G;
		return nullptr;
	}
}

ABFBallActor::ABFBallActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	BallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	SetRootComponent(BallMesh);
	BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BallMesh->SetGenerateOverlapEvents(false);
	BandMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Band"));
	BandMesh->SetupAttachment(BallMesh);
	BandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Band2Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Band2"));
	Band2Mesh->SetupAttachment(BallMesh);
	Band2Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CustomBallMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BallCustom"));
	CustomBallMesh->SetupAttachment(BallMesh);
	CustomBallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CustomBallMesh->SetGenerateOverlapEvents(false);
	// P8-Debugringe (Mesh/Material in BeginPlay, hier nur anlegen + ausblenden).
	const FRotator RingRots[3] = { FRotator(90.f, 0.f, 0.f), FRotator(0.f, 0.f, 90.f), FRotator::ZeroRotator };
	for (int32 i = 0; i < 3; ++i)
	{
		UStaticMeshComponent* Ring = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebugBallRing%d"), i));
		Ring->SetupAttachment(BallMesh);
		Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ring->SetGenerateOverlapEvents(false);
		Ring->SetRelativeRotation(RingRots[i]);
		Ring->SetVisibility(false);
		DebugBallRings.Add(Ring);
	}
}

void ABFBallActor::BeginPlay()
{
	Super::BeginPlay();
	// P12k: Sichtmodell "Simple soccer football" (zwei Materialsektionen
	// weiss/schwarz, OBJ auf Radius 100 cm normiert). BallMesh ist die
	// Wurzel und traegt weiter die Skalierung BallRadius/50 * BallVisualScale
	// (wie die fruehere Engine-Sphere mit Radius 50); die Custom-Sektion
	// haengt mit relativer Skala 0.5 darunter -> Radius BallRadius * Scale.
	const float ParentScale = BFConfig::BallRadius / 50.f * BFConfig::BallVisualScale;
	BallMesh->SetRelativeScale3D(FVector(ParentScale));

	bool bCustomBall = false;
	FString ObjText, ObjSource;
	TArray<FVector> AllVerts;
	TArray<FVector2D> AllUVs;
	TArray<FVector> AllNormals;
	TArray<FBallObjGroup> Groups;
	if (LoadBallObjText(ObjText, ObjSource) && ParseBallObj(ObjText, AllVerts, AllUVs, AllNormals, Groups))
	{
		const FBallObjGroup* White = FindBallGroup(Groups, TEXT("white"));
		const FBallObjGroup* Black = FindBallGroup(Groups, TEXT("black"));
		TArray<FVector> WV, WN, BV, BN;
		TArray<int32> WI, BI;
		TArray<FVector2D> WUV, BUV;
		if (White && Black
			&& BuildBallSection(*White, AllVerts, AllUVs, AllNormals, WV, WI, WN, WUV)
			&& BuildBallSection(*Black, AllVerts, AllUVs, AllNormals, BV, BI, BN, BUV))
		{
			UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ball/M_Ball"));
			UTexture* TexWhite = LoadObject<UTexture>(nullptr, TEXT("/Game/Ball/Textures/T_BallWhite"));
			UTexture* TexBlack = LoadObject<UTexture>(nullptr, TEXT("/Game/Ball/Textures/T_BallBlack"));
			UMaterialInterface* Fallback = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
			if (!Fallback) Fallback = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
			auto MakeMaterial = [&](UTexture* Tex, const FLinearColor& FallbackColor) -> UMaterialInstanceDynamic*
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent ? Parent : Fallback, this);
				if (!D) return nullptr;
				if (Parent)
				{
					if (Tex) D->SetTextureParameterValue(TEXT("Tex"), Tex);
					D->SetVectorParameterValue(TEXT("Color"), FLinearColor::White);
					D->SetScalarParameterValue(TEXT("Roughness"), 0.42f);
					D->SetScalarParameterValue(TEXT("Specular"), 0.45f);
				}
				else
				{
					D->SetVectorParameterValue(TEXT("Color"), FallbackColor);
					D->SetScalarParameterValue(TEXT("Roughness"), 0.42f);
				}
				return D;
			};
			BallMatWhite = MakeMaterial(TexWhite, FLinearColor(0.92f, 0.92f, 0.90f));
			BallMatBlack = MakeMaterial(TexBlack, FLinearColor(0.04f, 0.04f, 0.05f));
			CustomBallMesh->CreateMeshSection(0, WV, WI, WN, WUV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			CustomBallMesh->CreateMeshSection(1, BV, BI, BN, BUV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			if (BallMatWhite) CustomBallMesh->SetMaterial(0, BallMatWhite);
			if (BallMatBlack) CustomBallMesh->SetMaterial(1, BallMatBlack);
			CustomBallMesh->SetRelativeScale3D(FVector(0.5f));
			CustomBallMesh->SetCastShadow(true);
			BallMesh->SetStaticMesh(nullptr);
			bCustomBall = true;
			UE_LOG(LogTemp, Log, TEXT("P12k: Ballmodell geladen aus %s: weiss=%d Dreiecke, schwarz=%d Dreiecke, Material=%s, Texturen=%d/%d"),
				*ObjSource, WI.Num() / 3, BI.Num() / 3, Parent ? TEXT("/Game/Ball/M_Ball") : TEXT("BasicShape-Fallback"),
				TexWhite ? 1 : 0, TexBlack ? 1 : 0);
		}
	}
	if (!bCustomBall)
	{
		// Fallback: alte Engine-Sphere + zwei Cyan-Baender.
		if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")))
		{
			BallMesh->SetStaticMesh(Sphere);
			UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
			if (!Parent) Parent = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, this);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.92f, 0.96f, 1.0f)); // heller Ballkern
			D->SetScalarParameterValue(TEXT("Roughness"), 0.35f);
			BallMesh->SetMaterial(0, D);
		}
	}
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder")))
	{
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
		if (!Parent) Parent = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
		if (!bCustomBall)
		{
			auto PaintBand = [&](UStaticMeshComponent* C, FRotator Rot)
			{
				C->SetStaticMesh(Cyl);
				C->SetRelativeRotation(Rot);
				C->SetRelativeScale3D(FVector(91.8f * BFConfig::BallVisualScale / 50.f / ParentScale,
					91.8f * BFConfig::BallVisualScale / 50.f / ParentScale, 16.f * BFConfig::BallVisualScale / 100.f / ParentScale));
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, this);
				D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.62f, 0.86f));
				D->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
				C->SetMaterial(0, D);
			};
			PaintBand(BandMesh, FRotator(90.f, 0, 0));
			PaintBand(Band2Mesh, FRotator(0, 0, 90.f));
		}
		// P8-Debugringe: drei gruenefarbene Aequatorringe, 6 uu ausserhalb
		// der physikalischen Balloberflaeche (Radius BallRadius + 6).
		for (UStaticMeshComponent* Ring : DebugBallRings)
		{
			Ring->SetStaticMesh(Cyl);
			Ring->SetRelativeScale3D(FVector((BFConfig::BallRadius + 6.f) / 50.f / ParentScale,
				(BFConfig::BallRadius + 6.f) / 50.f / ParentScale, 7.f / 100.f / ParentScale));
			BFPaintDebugMesh(Ring, FLinearColor(0.f, 1.f, 0.5f));
		}
	}
}

void ABFBallActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFBallActor, SimPos);
	DOREPLIFETIME(ABFBallActor, SimVel);
	DOREPLIFETIME(ABFBallActor, SimRot);
	DOREPLIFETIME(ABFBallActor, SimAngVel);
}

void ABFBallActor::SetSimState(const FVector& Pos, const FVector& Vel)
{
	SetSimState(Pos, Vel, FQuat::Identity, FVector::ZeroVector);
}

void ABFBallActor::SetSimState(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel)
{
	SimPos = Pos; SimVel = Vel; SimRot = Rot; SimAngVel = AngVel;
	// Nur merken; die Anzeige setzt ABFGameMode::Tick je Bild per
	// ApplyRenderAlpha (auf Clients glaettet Tick).
	RenderInterp.Push(Pos, Rot, BFConfig::BallRenderSnapDistance);
}

void ABFBallActor::ApplyRenderAlpha(float Alpha)
{
	if (!RenderInterp.bValid) return;
	SetActorLocation(RenderInterp.Position(Alpha));
	// Legacy liefert keine Ball-Orientierung (Rollen kommt dort aus Tick).
	if (GetBFPhysicsBackend() == EBFPhysBackend::RocketSim) SetActorRotation(RenderInterp.Rotation(Alpha));
}

void ABFBallActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// P8: Debugringe r=91.25+6 als sichtbare Komponenten (Sichtbarkeit
	// je CVar pro Tick; DrawDebug-Sphaere landete nicht im Screenshot).
	{
		const bool bShow = BFShowHitboxEnabled() && GetNetMode() != NM_DedicatedServer;
		for (UStaticMeshComponent* Ring : DebugBallRings)
		{
			if (Ring && Ring->IsVisible() != bShow) Ring->SetVisibility(bShow);
		}
		if (bShow)
		{
			static bool bLoggedBallRings = false;
			if (!bLoggedBallRings)
			{
				bLoggedBallRings = true;
				UE_LOG(LogTemp, Log, TEXT("P8-Debug: Ballringe sichtbar (%d Ringe, Ring0 sichtbar=%d)"),
					DebugBallRings.Num(),
					(DebugBallRings.Num() > 0 && DebugBallRings[0]) ? DebugBallRings[0]->IsVisible() : 0);
			}
		}
	}
	if (GetNetMode() == NM_Client)
	{
		float Alpha = 1.f - FMath::Exp(-16.f * DeltaSeconds);
		SetActorLocation(FMath::Lerp(GetActorLocation(), SimPos, Alpha));
	}
	if (GetBFPhysicsBackend() == EBFPhysBackend::RocketSim)
	{
		// P7b-Fund 2: RocketSim liefert die Ball-Orientierung (SimRot) -
		// interpolieren (Slerp), nicht aus SimAngVel integrieren und
		// keinen Geschwindigkeits-Fallback anwenden (auch bei AngVel ≈ 0).
		// Standalone/Host: exakt per ApplyRenderAlpha; nur Clients glaetten.
		if (GetNetMode() == NM_Client)
		{
			float Alpha = 1.f - FMath::Exp(-16.f * DeltaSeconds);
			SetActorRotation(FRotator(FQuat::Slerp(GetActorTransform().GetRotation(), SimRot, Alpha)));
		}
	}
	else if (SimAngVel.SizeSquared() > 0.0001f)
	{
		// Legacy: sichtbare Rotation aus der Winkelgeschwindigkeit
		// integrieren: DeltaRot = FQuat(AngVelNorm, |AngVel|*Dt).
		SetActorRotation(FRotator(FQuat(SimAngVel.GetSafeNormal(), SimAngVel.Size() * DeltaSeconds) * GetActorTransform().GetRotation()));
	}
	else if (SimVel.SizeSquared() > 100.f)
	{
		// Legacy-Fallback: Rollen aus der Geschwindigkeit. Achse = Up x V
		// (gleiche Richtung wie die AngVel-Integration in StepBall,
		// dort AngVel = Cross(Up, Vel)/r - nicht umgekehrt).
		FVector Axis = FVector::CrossProduct(FVector::UpVector, SimVel).GetSafeNormal();
		if (!Axis.IsNearlyZero())
		{
			const float Angle = SimVel.Size() * DeltaSeconds / BFConfig::BallRadius;
			AddActorWorldRotation(FQuat(Axis, Angle));
		}
	}
}
