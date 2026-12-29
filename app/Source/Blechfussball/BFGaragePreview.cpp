#include "BFGaragePreview.h"
#include "BFCarActor.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"

ABFGaragePreview::ABFGaragePreview()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	// Schraeg von vorn links auf das Auto am Ursprung (Fahrzeug-X = vorne).
	Capture->SetRelativeLocation(FVector(185.f, -210.f, 105.f));
	// Blick auf die Fahrzeugmitte (Raeder stehen unter dem Actor-Ursprung).
	Capture->SetRelativeRotation((FVector(8.f, 0.f, 6.f) - FVector(185.f, -210.f, 105.f)).Rotation());
	Capture->FOVAngle = 35.f;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	auto MakeLight = [this](const TCHAR* Name, const FVector& Pos, float Candela, const FLinearColor& Color)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
		L->SetupAttachment(Root);
		L->SetMobility(EComponentMobility::Movable);
		L->SetRelativeLocation(Pos);
		L->IntensityUnits = ELightUnits::Candelas;
		L->Intensity = Candela;
		L->LightColor = Color.ToFColor(true);
		L->AttenuationRadius = 1200.f; // bleibt weit unter der Arena
		L->SourceRadius = 40.f;
		return L;
	};
	KeyLight = MakeLight(TEXT("KeyLight"), FVector(230.f, -120.f, 260.f), 40.f, FLinearColor(1.f, 0.96f, 0.90f));
	RimLight = MakeLight(TEXT("RimLight"), FVector(-60.f, -330.f, 120.f), 20.f, FLinearColor(0.80f, 0.90f, 1.f));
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
	if (!PreviewCar) return;
	Capture->ShowOnlyActors.Add(PreviewCar);
	// Die Aufnahmekamera zaehlt nicht fuers Textur-Streaming: volle Aufloesung erzwingen.
	PreviewCar->ForEachComponent<UPrimitiveComponent>(false, [](UPrimitiveComponent* C) { C->bForceMipStreaming = true; });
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

void ABFGaragePreview::SetPreviewPose(int32 Model, int32 InTeam, float InYawDeg)
{
	bActive = false; // keine Eigendrehung
	Capture->bCaptureEveryFrame = true;
	YawDeg = InYawDeg;
	if (!PreviewCar) return;
	PreviewCar->SetPreviewModel(Model);
	PreviewCar->SetTeamVisual(InTeam);
	PreviewCar->SetActorRotation(FRotator(0.f, YawDeg, 0.f));
}

void ABFGaragePreview::ExportPreview(const FString& Dir, const FString& FileName)
{
	UKismetRenderingLibrary::ExportRenderTarget(this, RenderTarget, Dir, FileName);
}

void ABFGaragePreview::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive || !PreviewCar) return;
	YawDeg = FMath::Fmod(YawDeg + DeltaSeconds * 22.f, 360.f);
	PreviewCar->SetActorRotation(FRotator(0.f, YawDeg, 0.f));
}
