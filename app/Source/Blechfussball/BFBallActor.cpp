#include "BFBallActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Net/UnrealNetwork.h"
#include "BFConfig.h"
#include "BFDebug.h"
#include "BFPhysics.h"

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
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")))
	{
		BallMesh->SetStaticMesh(Sphere);
		// Engine-Sphere hat Radius 50 cm (Durchmesser 100); Zielradius
		// BFConfig::BallRadius (91.25) - P9: nur sichtbar mit
		// BallVisualScale (Physik/Debug-Ringe bleiben bei BallRadius).
		BallMesh->SetRelativeScale3D(FVector(BFConfig::BallRadius / 50.f * BFConfig::BallVisualScale));
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
		if (!Parent) Parent = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, this);
		D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.92f, 0.96f, 1.0f)); // heller Ballkern
		D->SetScalarParameterValue(TEXT("Roughness"), 0.35f);
		BallMesh->SetMaterial(0, D);
	}
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder")))
	{
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
		if (!Parent) Parent = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
		auto PaintBand = [&](UStaticMeshComponent* C, FRotator Rot)
		{
			C->SetStaticMesh(Cyl);
			C->SetRelativeRotation(Rot);
			// Baender gehoeren zur sichtbaren Kugel: Radius/Hoehe mit
			// BallVisualScale, relative Skala durch die tatsaechliche
			// BallMesh-Skala teilen (inkl. Sichtfaktor).
			const float ParentScale = BFConfig::BallRadius / 50.f * BFConfig::BallVisualScale;
			C->SetRelativeScale3D(FVector(91.8f * BFConfig::BallVisualScale / 50.f / ParentScale,
				91.8f * BFConfig::BallVisualScale / 50.f / ParentScale, 16.f * BFConfig::BallVisualScale / 100.f / ParentScale));
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, this);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.62f, 0.86f));
			D->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
			C->SetMaterial(0, D);
		};
		// Zwei senkrecht stehende Cyan-Baender (Zylinderachse entlang X bzw. Y).
		PaintBand(BandMesh, FRotator(90.f, 0, 0));
		PaintBand(Band2Mesh, FRotator(0, 0, 90.f));
		// P8-Debugringe: drei gruenefarbene Aequatorringe, 6 uu ausserhalb
		// der physikalischen Balloberflaeche (Radius BallRadius + 6).
		// Relative-Skala durch die tatsaechliche (sichtlich skalierte)
		// BallMesh-Skala teilen, damit der Welt-Radius BallRadius+6
		// bleibt und nicht mit der sichtbaren Kugel schrumpft.
		const float BallParentScale = BFConfig::BallRadius / 50.f * BFConfig::BallVisualScale;
		for (UStaticMeshComponent* Ring : DebugBallRings)
		{
			Ring->SetStaticMesh(Cyl);
			Ring->SetRelativeScale3D(FVector((BFConfig::BallRadius + 6.f) / 50.f / BallParentScale,
				(BFConfig::BallRadius + 6.f) / 50.f / BallParentScale, 7.f / 100.f / BallParentScale));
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
