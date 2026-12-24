#include "BFBallActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Net/UnrealNetwork.h"
#include "BFConfig.h"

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
}

void ABFBallActor::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")))
	{
		BallMesh->SetStaticMesh(Sphere);
		// Engine-Sphere hat Radius 50 cm (Durchmesser 100).
		BallMesh->SetRelativeScale3D(FVector(1.825f));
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
			// Ballradius 91.25 cm; Engine-Zylinder: Radius 50, Hoehe 100.
			// BandMesh haengt an BallMesh (Scale 1.825): Relative-Skala dadurch teilen.
			C->SetRelativeScale3D(FVector(91.8f / 50.f / 1.825f, 91.8f / 50.f / 1.825f, 16.f / 100.f / 1.825f));
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Parent, this);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.62f, 0.86f));
			D->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
			C->SetMaterial(0, D);
		};
		// Zwei senkrecht stehende Cyan-Baender (Zylinderachse entlang X bzw. Y).
		PaintBand(BandMesh, FRotator(90.f, 0, 0));
		PaintBand(Band2Mesh, FRotator(0, 0, 90.f));
	}
}

void ABFBallActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFBallActor, SimPos);
	DOREPLIFETIME(ABFBallActor, SimVel);
}

void ABFBallActor::SetSimState(const FVector& Pos, const FVector& Vel)
{
	SimPos = Pos; SimVel = Vel;
	if (GetNetMode() == NM_ListenServer || GetNetMode() == NM_Standalone)
	{
		SetActorLocation(Pos);
	}
}

void ABFBallActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_Client)
	{
		float Alpha = 1.f - FMath::Exp(-16.f * DeltaSeconds);
		SetActorLocation(FMath::Lerp(GetActorLocation(), SimPos, Alpha));
	}
	if (SimVel.SizeSquared() > 100.f)
	{
		// Rollen des Balls aus der Geschwindigkeit (Achse = V x Up).
		FVector Axis = FVector::CrossProduct(SimVel, FVector::UpVector).GetSafeNormal();
		if (!Axis.IsNearlyZero())
		{
			const float Angle = SimVel.Size() * DeltaSeconds / BFConfig::BallRadius;
			AddActorWorldRotation(FQuat(Axis, Angle));
		}
	}
}
