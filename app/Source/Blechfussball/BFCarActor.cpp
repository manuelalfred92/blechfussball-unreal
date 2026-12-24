#include "BFCarActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Net/UnrealNetwork.h"
#include "BFConfig.h"

ABFCarActor::ABFCarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(BodyMesh);
	BodyMesh->SetMobility(EComponentMobility::Movable);
	BodyMesh->SetGenerateOverlapEvents(false);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CabinMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabin"));
	CabinMesh->SetupAttachment(BodyMesh);
	CabinMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WheelFL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelFL"));
	WheelFR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelFR"));
	WheelRL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelRL"));
	WheelRR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelRR"));
	for (UStaticMeshComponent* W : {WheelFL, WheelFR, WheelRL, WheelRR})
	{
		W->SetupAttachment(BodyMesh);
		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		W->SetGenerateOverlapEvents(false);
	}
	SpoilerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Spoiler"));
	SpoilerMesh->SetupAttachment(BodyMesh);
	SpoilerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FrontBumper = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrontBumper"));
	FrontBumper->SetupAttachment(BodyMesh);
	FrontBumper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RearBumper = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RearBumper"));
	RearBumper->SetupAttachment(BodyMesh);
	RearBumper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
	FlameMesh->SetupAttachment(BodyMesh);
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh->SetVisibility(false);
	HubFL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubFL"));
	HubFR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubFR"));
	HubRL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubRL"));
	HubRR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HubRR"));
	UStaticMeshComponent* Hubs[4] = {HubFL, HubFR, HubRL, HubRR};
	UStaticMeshComponent* Wheels[4] = {WheelFL, WheelFR, WheelRL, WheelRR};
	for (int32 i = 0; i < 4; ++i)
	{
		Hubs[i]->SetupAttachment(Wheels[i]);
		Hubs[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	NameTag = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameTag"));
	NameTag->SetupAttachment(BodyMesh);
	NameTag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NameTag->SetHorizontalAlignment(EHTA_Center);
	NameTag->TextRenderColor = FColor::White;
	NameTag->WorldSize = 38.f;
	NameTag->SetRelativeLocation(FVector(0, 0, 70.f));
}

void ABFCarActor::BeginPlay()
{
	Super::BeginPlay();
	// Engine-PrimitiveMeshes (keine externen Assets).
	if (UStaticMesh* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")))
	{
		BodyMesh->SetStaticMesh(Box);
		BodyMesh->SetRelativeScale3D(FVector(1.18f, 0.84f, 0.36f));
		CabinMesh->SetStaticMesh(Box);
		CabinMesh->SetRelativeLocation(FVector(0, 0, 18.f));
		CabinMesh->SetRelativeScale3D(FVector(0.5f, 0.6f, 0.18f));
		for (UStaticMeshComponent* W : {WheelFL, WheelFR, WheelRL, WheelRR})
		{
			W->SetStaticMesh(Box);
			W->SetRelativeScale3D(FVector(0.24f, 0.22f, 0.22f));
		}
		WheelFL->SetRelativeLocation(FVector(42.f, 42.f, -16.f));
		WheelFR->SetRelativeLocation(FVector(42.f, -42.f, -16.f));
		WheelRL->SetRelativeLocation(FVector(-42.f, 42.f, -16.f));
		WheelRR->SetRelativeLocation(FVector(-42.f, -42.f, -16.f));
		SpoilerMesh->SetStaticMesh(Box);
		SpoilerMesh->SetRelativeLocation(FVector(-48.f, 0, 34.f));
		SpoilerMesh->SetRelativeScale3D(FVector(0.22f, 0.78f, 0.07f));
		FrontBumper->SetStaticMesh(Box);
		FrontBumper->SetRelativeLocation(FVector(62.f, 0, -6.f));
		FrontBumper->SetRelativeScale3D(FVector(0.14f, 0.82f, 0.18f));
		RearBumper->SetStaticMesh(Box);
		RearBumper->SetRelativeLocation(FVector(-62.f, 0, -6.f));
		RearBumper->SetRelativeScale3D(FVector(0.14f, 0.82f, 0.18f));
		for (UStaticMeshComponent* H : {HubFL, HubFR, HubRL, HubRR})
		{
			H->SetStaticMesh(Box);
			// Hub haengt am Rad (eigene Skala): Flaeche in X/Z, duenn in Y (Radachse).
			H->SetRelativeScale3D(FVector(0.7f, 0.35f, 0.7f));
			H->SetRelativeLocation(FVector(0, 0, 0));
		}
	}
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")))
	{
		FlameMesh->SetStaticMesh(Sphere);
		FlameMesh->SetRelativeLocation(FVector(-78.f, 0, -2.f));
		FlameMesh->SetRelativeScale3D(FVector(1.3f, 0.5f, 0.5f));
	}
	// Teamfarben ueber einfarbige Material-Instanzen (Color-Parameter).
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (!Base) Base = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	auto Paint = [&](UStaticMeshComponent* C, FLinearColor Col, float Rough = 0.6f)
	{
		if (!C) return;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		C->SetMaterial(0, D);
		D->SetVectorParameterValue(TEXT("Color"), Col);
		D->SetScalarParameterValue(TEXT("Roughness"), Rough);
	};
	FLinearColor TeamCol = Team == 0 ? FLinearColor(0.1f, 0.45f, 1.0f) : FLinearColor(1.0f, 0.55f, 0.08f);
	FLinearColor HubCol = Team == 0 ? FLinearColor(0.4f, 0.8f, 1.6f) : FLinearColor(1.6f, 0.9f, 0.3f);
	Paint(BodyMesh, TeamCol, 0.45f);
	// Dunkle Kabine / Fenster (spiegelnder Look)
	Paint(CabinMesh, FLinearColor(0.05f, 0.08f, 0.12f), 0.15f);
	Paint(SpoilerMesh, TeamCol, 0.45f);
	FLinearColor Dark(0.05f, 0.05f, 0.06f);
	FLinearColor BumperCol(0.16f, 0.16f, 0.18f);
	for (UStaticMeshComponent* W : {WheelFL, WheelFR, WheelRL, WheelRR}) Paint(W, Dark, 0.9f);
	for (UStaticMeshComponent* H : {HubFL, HubFR, HubRL, HubRR}) Paint(H, HubCol, 0.3f);
	Paint(FrontBumper, BumperCol, 0.5f);
	Paint(RearBumper, BumperCol, 0.5f);
	// HDR-Flamme (bloomt bei Boost)
	Paint(FlameMesh, FLinearColor(2.6f, 1.2f, 0.25f), 0.35f);
	if (!PlayerNameText.IsEmpty()) NameTag->SetText(FText::FromString(PlayerNameText));
	SetTeamVisual(Team);
}

void ABFCarActor::SetTeamVisual(int32 InTeam)
{
	Team = InTeam;
	if (NameTag) NameTag->TextRenderColor = InTeam == 0 ? FColor(80, 160, 255) : FColor(255, 150, 40);
}

void ABFCarActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFCarActor, Slot);
	DOREPLIFETIME(ABFCarActor, Team);
	DOREPLIFETIME(ABFCarActor, SimPos);
	DOREPLIFETIME(ABFCarActor, SimVel);
	DOREPLIFETIME(ABFCarActor, SimYaw);
	DOREPLIFETIME(ABFCarActor, SimPitch);
	DOREPLIFETIME(ABFCarActor, SimRoll);
	DOREPLIFETIME(ABFCarActor, SimBoost);
	DOREPLIFETIME(ABFCarActor, bSimActive);
	DOREPLIFETIME(ABFCarActor, bSimGrounded);
	DOREPLIFETIME(ABFCarActor, bSimSupersonic);
	DOREPLIFETIME(ABFCarActor, bSimBoosting);
	DOREPLIFETIME(ABFCarActor, SimRespawnTimer);
}

void ABFCarActor::SetSimState(const FVector& Pos, const FVector& Vel, float Yaw, float Pitch, float Roll, float Boost, bool Active, bool Grounded, bool Supersonic, bool Boosting, float RespawnTimer)
{
	SimPos = Pos; SimVel = Vel; SimYaw = Yaw; SimPitch = Pitch; SimRoll = Roll;
	SimBoost = Boost; bSimActive = Active; bSimGrounded = Grounded;
	bSimSupersonic = Supersonic; bSimBoosting = Boosting; SimRespawnTimer = RespawnTimer;
	if (GetNetMode() == NM_DedicatedServer) return;
	if (GetNetMode() == NM_ListenServer)
	{
		SetActorLocation(Pos);
		SetActorRotation(FRotator(Pitch * 57.2958f, Yaw, Roll * 57.2958f));
	}
}

static float LerpAngleDeg(float A, float B, float Alpha)
{
	float D = FMath::Fmod(B - A + 540.f, 360.f) - 180.f;
	if (D < -180.f) D += 360.f;
	return A + D * Alpha;
}

void ABFCarActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_Client)
	{
		// Sanfte Interpolation zu repliziertem Zustand (kein Lockstep).
		float Alpha = 1.f - FMath::Exp(-14.f * DeltaSeconds);
		SetActorLocation(FMath::Lerp(GetActorLocation(), SimPos, Alpha));
		FRotator Cur = GetActorRotation();
		SetActorRotation(FRotator(LerpAngleDeg(Cur.Pitch, SimPitch * 57.2958f, Alpha), LerpAngleDeg(Cur.Yaw, SimYaw, Alpha), SimRoll * 57.2958f));
	}
	else if (GetNetMode() == NM_Standalone)
	{
		SetActorLocation(SimPos);
		SetActorRotation(FRotator(SimPitch * 57.2958f, SimYaw, SimRoll * 57.2958f));
	}
	SetActorHiddenInGame(!bSimActive);
	// Boost-Flamme (nur Darstellung)
	if (FlameMesh)
	{
		bool bShow = bSimActive && bSimBoosting;
		if (FlameMesh->IsVisible() != bShow) FlameMesh->SetVisibility(bShow);
		if (bShow && GetWorld())
			FlameMesh->SetRelativeScale3D(FVector(1.1f + 0.3f * FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 22.f)), 0.5f, 0.5f));
	}
	// Rollen der Raeder bei Bewegung (nur Darstellung)
	if (WheelFL && bSimActive)
	{
		float Spin = SimVel.Size() * DeltaSeconds / 30.f;
		for (UStaticMeshComponent* W : {WheelFL, WheelFR, WheelRL, WheelRR})
			if (W) W->AddRelativeRotation(FRotator(0, 0, Spin * 57.2958f));
	}
}
