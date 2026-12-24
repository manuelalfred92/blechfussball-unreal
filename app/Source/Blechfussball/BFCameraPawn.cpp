#include "BFCameraPawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "BFPlayerController.h"
#include "BFCarActor.h"
#include "BFBallActor.h"
#include "BFGameMode.h"
#include "BFGameState.h"
#include "BFSettings.h"

static void LookAtTarget(ABFCameraPawn* Pawn, const FVector& Target)
{
	FVector Dir = Target - Pawn->GetActorLocation();
	if (Dir.SizeSquared() < 1.f) return;
	float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
	float Pitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Dir.Z, FMath::Sqrt(Dir.X * Dir.X + Dir.Y * Dir.Y))), -30.f, 35.f);
	// SpringArm mit bUsePawnControlRotation=false folgt der Pawn-Rotation
	// NICHT: die Welt-Rotation kommt aus der relativen Rotation des Arms.
	if (Pawn->Boom) Pawn->Boom->SetRelativeRotation(FRotator(Pitch, Yaw, 0.f));
}

ABFCameraPawn::ABFCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	SetRootComponent(Boom);
	Boom->bUsePawnControlRotation = false;
	// Kamera wird direkt positioniert (Arm-Laenge 0): Arena-Visuals haben
	// NoCollision, die SpringArm-Kollision greift daher nicht.
	Boom->TargetArmLength = 0.f;
	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(Boom);
	Cam->FieldOfView = G_BFSettings.CameraFov;
}

void ABFCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Auf Clients wird der Pawn nicht possesset (die PC hat dort keine Netz-Autoritaet
	// fuer lokal gespawnpte Pawns), sondern nur als ViewTarget gesetzt: dann gibt es
	// keinen Controller, also auf die lokale PlayerController zurueckfallen.
	ABFPlayerController* PC = Cast<ABFPlayerController>(GetController());
	if (!PC && GetWorld()) PC = Cast<ABFPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!PC) return;
	// Spielstand aus dem replizierten GameState lesen (auf Clients ist GetAuthGameMode() leer).
	int32 CamState = 0;
	if (const ABFGameState* GS = PC->GetWorld()->GetGameState<ABFGameState>()) CamState = GS->MatchState;
	else if (ABFGameMode* GM = PC->BFGameMode()) CamState = GM->MatchStateForCamera();
	ABFCarActor* Car = PC->LocalCar();
	if (!Car || CamState == 0)
	{
		// Menue-Orbit um die Arena
		MenuOrbitAngle += DeltaSeconds * 0.08f;
		FVector Center(0, 0, 400);
		FVector Desired = Center + FVector(FMath::Cos(MenuOrbitAngle) * 3200.f, FMath::Sin(MenuOrbitAngle) * 3200.f, 1100.f);
		SetActorLocation(FMath::Lerp(GetActorLocation(), Desired, 1.f - FMath::Exp(-3.f * DeltaSeconds)));
		LookAtTarget(this, Center);
		return;
	}
	// Verfolgungskamera: Position = Auto minus Blickrichtung * Abstand, auf
	// die Arena geklemmt (sonst landet sie hinter der Torwand beim Kickoff).
	FVector CarPos = Car->GetActorLocation();
	FVector Fwd(FMath::Cos(FMath::DegreesToRadians(Car->SimYaw)), FMath::Sin(FMath::DegreesToRadians(Car->SimYaw)), 0.f);
	FVector LookTarget = CarPos + Fwd * 1000.f + FVector(0, 0, 120);
	if (PC->bBallCam && PC->LocalBall())
	{
		FVector ToBall = PC->LocalBall()->GetActorLocation() - CarPos;
		ToBall.Z = 0;
		if (ToBall.SizeSquared() > 1.f) { Fwd = ToBall.GetSafeNormal(); LookTarget = PC->LocalBall()->GetActorLocation(); }
	}
	// Abstand so weit verkürzen, bis die Kamera im Spielfeld steht (45°-Ecken
	// und Torräume sonst schlucken sie bei Kickoff/Training).
	auto InsideField = [](const FVector& P) {
		return FMath::Abs(P.X) < 5080.f && FMath::Abs(P.Y) < 4046.f && (FMath::Abs(P.X) + FMath::Abs(P.Y)) < 8010.f && P.Z > 120.f && P.Z < 2000.f;
	};
	FVector Desired = CarPos;
	for (float Frac : {1.f, 0.75f, 0.55f, 0.35f, 0.18f, 0.f})
	{
		FVector Try = CarPos - Fwd * (G_BFSettings.CameraDistance * Frac) + FVector(0, 0, G_BFSettings.CameraHeight);
		if (InsideField(Try)) { Desired = Try; break; }
		Desired = Try;
	}
	SetActorLocation(FMath::Lerp(GetActorLocation(), Desired, 1.f - FMath::Exp(-10.f * DeltaSeconds)));
	LookAtTarget(this, LookTarget);
	if (Cam) Cam->FieldOfView = G_BFSettings.CameraFov;
}
