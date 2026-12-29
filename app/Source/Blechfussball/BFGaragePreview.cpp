#include "BFGaragePreview.h"
#include "BFCarActor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"

ABFGaragePreview::ABFGaragePreview()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	// Schraeg von vorn links auf das Auto am Ursprung (Fahrzeug-X = vorne).
	Capture->SetRelativeLocation(FVector(185.f, -210.f, 105.f));
	Capture->SetRelativeRotation((FVector(0.f, 0.f, 30.f) - FVector(185.f, -210.f, 105.f)).Rotation());
	Capture->FOVAngle = 35.f;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
}

void ABFGaragePreview::BeginPlay()
{
	Super::BeginPlay();
	RenderTarget = NewObject<UTextureRenderTarget2D>(this);
	RenderTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8;
	RenderTarget->ClearColor = FLinearColor(0.02f, 0.05f, 0.12f, 1.f);
	RenderTarget->bAutoGenerateMips = false;
	RenderTarget->InitAutoFormat(640, 400);
	RenderTarget->UpdateResourceImmediate(true);
	Capture->TextureTarget = RenderTarget;

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PreviewCar = GetWorld()->SpawnActor<ABFCarActor>(ABFCarActor::StaticClass(), GetActorLocation(),
		FRotator(0.f, YawDeg, 0.f), Params);
	if (PreviewCar) Capture->ShowOnlyActors.Add(PreviewCar);
}

void ABFGaragePreview::SetPreviewModel(int32 Model)
{
	if (PreviewCar) PreviewCar->SetPreviewModel(Model);
}

void ABFGaragePreview::SetPreviewActive(bool bInActive)
{
	bActive = bInActive;
	Capture->bCaptureEveryFrame = bActive;
	if (bActive) Capture->CaptureScene();
}

void ABFGaragePreview::RotateBy(float DeltaDeg)
{
	YawDeg = FMath::Fmod(YawDeg + DeltaDeg, 360.f);
	if (PreviewCar) PreviewCar->SetActorRotation(FRotator(0.f, YawDeg, 0.f));
	if (bActive) Capture->CaptureScene();
}

void ABFGaragePreview::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive || !PreviewCar) return;
	YawDeg = FMath::Fmod(YawDeg + DeltaSeconds * 22.f, 360.f);
	PreviewCar->SetActorRotation(FRotator(0.f, YawDeg, 0.f));
}
