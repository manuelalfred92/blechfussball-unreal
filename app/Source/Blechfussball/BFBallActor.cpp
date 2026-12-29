#include "BFBallActor.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "BFBallMesh.h"
#include "BFConfig.h"
#include "BFDebug.h"
#include "BFGameState.h"
#include "BFPhysics.h"
#include "BFSettings.h"

ABFBallActor::ABFBallActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	BallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	SetRootComponent(BallMesh);
	BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BallMesh->SetGenerateOverlapEvents(false);
	BlechMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BallBlech"));
	BlechMesh->SetupAttachment(BallMesh);
	BlechMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BlechMesh->SetGenerateOverlapEvents(false);
	LeatherMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallLeather"));
	LeatherMesh->SetupAttachment(BallMesh);
	LeatherMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeatherMesh->SetGenerateOverlapEvents(false);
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
	// BallMesh ist die Wurzel (ohne eigenes Mesh) und traegt die Skalierung
	// BallRadius/50 * BallVisualScale; die Sichtmodelle haben darunter Radius 50.
	const float ParentScale = BFConfig::BallRadius / 50.f * BFConfig::BallVisualScale;
	BallMesh->SetRelativeScale3D(FVector(ParentScale));

	// Blechball: drei Sektionen (helles Blech, dunkles Blech, leuchtende Naht).
	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ball/M_BallBlech"));
	if (!Parent) Parent = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	const BFBallMesh::FSection Sections[] = { BFBallMesh::Build(BFBallMesh::Silver), BFBallMesh::Build(BFBallMesh::Dark), BFBallMesh::Build(BFBallMesh::Seam) };
	const FLinearColor Colors[] = { FLinearColor(0.78f, 0.82f, 0.88f), FLinearColor(0.045f, 0.075f, 0.130f), FLinearColor(0.02f, 0.10f, 0.12f) };
	const float Metallic[] = { 0.25f, 0.45f, 0.f };
	const float Roughness[] = { 0.33f, 0.38f, 0.5f };
	for (int32 i = 0; i < 3; ++i)
	{
		const BFBallMesh::FSection& S = Sections[i];
		BlechMesh->CreateMeshSection(i, S.Verts, S.Indices, S.Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, this);
		D->SetVectorParameterValue(TEXT("Color"), Colors[i]);
		D->SetScalarParameterValue(TEXT("Metallic"), Metallic[i]);
		D->SetScalarParameterValue(TEXT("Roughness"), Roughness[i]);
		// Leichtes Eigenlicht: der Ball muss auch im Gegenlicht sichtbar sein.
		D->SetVectorParameterValue(TEXT("Glow"), i == 2 ? FLinearColor(0.10f, 1.6f, 2.4f) : Colors[i] * 0.22f);
		BlechMesh->SetMaterial(i, D);
	}
	BlechMesh->SetRelativeScale3D(FVector(0.5f)); // Radius 100 -> 50

	// Lederball: auf Radius 50 normiert und zentriert.
	if (UStaticMesh* Leather = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ball/Leder/SM_BallLeder")))
	{
		LeatherMesh->SetStaticMesh(Leather);
		const FBox Box = Leather->GetBoundingBox();
		const float Scale = 50.f / FMath::Max(1.f, (float)Box.GetExtent().GetMax());
		LeatherMesh->SetRelativeScale3D(FVector(Scale));
		LeatherMesh->SetRelativeLocation(-Box.GetCenter() * Scale);
		UE_LOG(LogTemp, Log, TEXT("Ball: Leder geladen, Halbmasse %s, Skala %.3f"), *Box.GetExtent().ToString(), Scale);
	}
	else UE_LOG(LogTemp, Warning, TEXT("Ball: /Game/Ball/Leder/SM_BallLeder fehlt, es bleibt der Blechball"));
	ApplyStyle(BFResolveBallStyle());

	// P8-Debugringe: drei gruenefarbene Aequatorringe, 6 uu ausserhalb
	// der physikalischen Balloberflaeche (Radius BallRadius + 6).
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder")))
	{
		for (UStaticMeshComponent* Ring : DebugBallRings)
		{
			Ring->SetStaticMesh(Cyl);
			Ring->SetRelativeScale3D(FVector((BFConfig::BallRadius + 6.f) / 50.f / ParentScale,
				(BFConfig::BallRadius + 6.f) / 50.f / ParentScale, 7.f / 100.f / ParentScale));
			BFPaintDebugMesh(Ring, FLinearColor(0.f, 1.f, 0.5f));
		}
	}
}

void ABFBallActor::ApplyStyle(int32 Style)
{
	if (Style == ShownStyle) return;
	ShownStyle = Style;
	const bool bLeather = Style == 1 && LeatherMesh->GetStaticMesh() != nullptr;
	BlechMesh->SetVisibility(!bLeather);
	LeatherMesh->SetVisibility(bLeather);
	UE_LOG(LogTemp, Log, TEXT("Ball: Stil %s"), bLeather ? TEXT("Leder") : TEXT("Blechball"));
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
	// Wahl des Hosts (repliziert), gilt fuer alle Spieler gleich.
	if (const ABFGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr) ApplyStyle(GS->BallStyle);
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
