#include "BFCameraPawn.h"
#include "BFConfig.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "BFPlayerController.h"
#include "BFCarActor.h"
#include "BFBallActor.h"
#include "BFGameMode.h"
#include "BFGameState.h"
#include "BFSettings.h"
#include "BFSim.h"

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

static void SetCameraRotation(ABFCameraPawn* Pawn, float PitchDeg, float YawDeg)
{
	if (Pawn->Boom) Pawn->Boom->SetRelativeRotation(FRotator(PitchDeg, YawDeg, 0.f));
}

static void SetCameraRotationFromLook(ABFCameraPawn* Pawn, const FVector& LookDir, const FVector& UpHint)
{
	if (Pawn->Boom) Pawn->Boom->SetRelativeRotation(BFCameraRig::CameraRotationFromLook(LookDir, UpHint));
}

static float ViewportAspect(ABFPlayerController* PC)
{
	int32 SizeX = 0, SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	return (SizeX > 0 && SizeY > 0) ? (float)SizeX / (float)SizeY : 16.f / 9.f;
}

ABFCameraPawn::ABFCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	// Nach GameMode/Auto/Ball (TG_PrePhysics) ticken, damit die Kamera die
	// Anzeigeposition desselben Bildes verfolgt.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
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
		FVector Center(0, 0, 800);
		FVector Desired = Center + FVector(FMath::Cos(MenuOrbitAngle) * 3400.f, FMath::Sin(MenuOrbitAngle) * 3400.f, 700.f);
		SetActorLocation(FMath::Lerp(GetActorLocation(), Desired, 1.f - FMath::Exp(-3.f * DeltaSeconds)));
		LookAtTarget(this, Center);
		BallCamState.bValid = false;
		bLastBallCam = false;
		return;
	}
	// Verfolgungskamera: Position = Auto minus Blickrichtung * Abstand, auf
	// die Arena geklemmt (sonst landet sie hinter der Torwand beim Kickoff).
	// P11-2: Orbitzentrum ist der ruhige Punkt angezeigte SimPos +
	// (0,0,23,69) in Welt-Hochachse (GetOrbitCenter), modusabhaengig aus
	// der angezeigten (interpolierten) Actor-Lage zurueckgerechnet - nicht
	// die Modellmitte, sonst wackelt die Kamera bei Flips.
	const FVector Center = Car->GetOrbitCenter();
	// P7b-Fund 1: Heading (BFHeadingYawDeg) - kein 180°-Sprung bei
	// Pitch > 90° / vertikalem Vorne; letzte Yaw halten.
	LastCarYawDeg = BFHeadingYawDeg(Car->GetActorQuat(), LastCarYawDeg); // angezeigte Lage, nicht der 60-Hz-Schritt
	FVector Fwd(FMath::Cos(FMath::DegreesToRadians(LastCarYawDeg)), FMath::Sin(FMath::DegreesToRadians(LastCarYawDeg)), 0.f);
	// Fwd bleibt nur die Blick-/Anfahrrichtung.
	const bool bBallCamActive = PC->bBallCam && PC->LocalBall() != nullptr;
	if (bBallCamActive != bLastBallCam)
	{
		BallCamState.bValid = false; // Moduswechsel: ohne Schleppe neu ansetzen
		bLastBallCam = bBallCamActive;
	}
	if (bBallCamActive)
	{
		// P11-1 Ballkamera (BFCameraRig): Ziel aus Orbitzentrum und
		// (interpolierter) Ballposition, dann Gier, Hoehenwinkel und
		// Abstand einzeln glaetten und Position UND Blick daraus bilden.
		// Bei horizontalem Ballabstand < 150 uu den letzten Gierwinkel halten.
		const FVector BallPos = PC->LocalBall()->GetActorLocation();
		const float Aspect = ViewportAspect(PC);
		// Wandfix: Fahrzeug-Hochachse aus der angezeigten Rotation
		// und Bodenkontakt; die Rig bildet daraus die weiche Hochachse U.
		const FVector CarUp = Car->GetActorQuat().GetUpVector();
		const BFCameraRig::FBallCameraResult Desired = BFCameraRig::ComputeBallCamera(
			Center, BallPos, G_BFSettings.CameraDistance, G_BFSettings.CameraHeight,
			G_BFSettings.CameraFov, Aspect, CarUp, Car->bSimGrounded, G_BFSettings.CameraAngle);
		// Gier im lokalen Rahmen halten, wenn der Ball in der Ebene
		// senkrecht zu U weniger als 150 uu entfernt ist.
		BFCameraRig::SmoothBallCamera(BallCamState, Desired, DeltaSeconds, Desired.HorizontalDist < 150.f);
		const FVector Position = BFCameraRig::SmoothedCameraPosition(Desired.Focus, BallCamState);
		const FVector LookDir = BFCameraRig::ComputeClampedLookDirection(Position, Center, BallPos,
			G_BFSettings.CameraFov, Aspect);
		SetActorLocation(Position);
		// Position folgt der Wand (lokale Hochachse), die Sicht bleibt aber
		// aufrecht in Welt-oben: die Wand darf nicht wie der Boden wirken.
		SetCameraRotationFromLook(this, LookDir, FVector::UpVector);
		if (Cam) Cam->FieldOfView = G_BFSettings.CameraFov;
		return;
	}
	// Blickziel knapp vor dem Auto (statt 1000 uu +120 hoch): Bei
	// Abstand 650, Hoehe 260 und FOV 75 liegt die Blickachse ~15,4 deg
	// unter der Horizontalen, das Auto selbst ~21,8 deg darunter -
	// also nur ~6,5 deg unter der Achse, d. h. im unteren Bildbereich
	// (ca. 64 % Bildhoehe bei 16:9), oberes Drittel bleibt Spielfeld.
	// Mit dem alten Ziel (1000 uu) lag das Auto ~14-28 deg unter der
	// Achse, also am/unter dem unteren Bildrand.
	// Wandfix: Autokamera in der Ebene senkrecht zur weichen
	// Hochachse U (Fahrzeug-Up, nur im Bodenkontakt), Blickziel
	// Center + FwdPlane*150 + U*40 und Rotation aus U - kein
	// Abstand 0, keine Position ausserhalb der Arena.
	const FVector CarUp = Car->GetActorQuat().GetUpVector();
	const BFCameraRig::FCarCameraResult Desired = BFCameraRig::ComputeCarCamera(
		Center, Fwd, G_BFSettings.CameraDistance, G_BFSettings.CameraHeight, CarUp, Car->bSimGrounded, G_BFSettings.CameraAngle);
	SetActorLocation(FMath::Lerp(GetActorLocation(), Desired.Position, 1.f - FMath::Exp(-10.f * DeltaSeconds)));
	FVector LookDir = Desired.LookTarget - GetActorLocation();
	if (LookDir.SizeSquared() < 1.f) LookDir = Desired.ForwardPlane;
	// Auch hier: Position lokal an der Wand, Sicht aufrecht in Welt-oben.
	SetCameraRotationFromLook(this, LookDir, FVector::UpVector);
	if (Cam) Cam->FieldOfView = G_BFSettings.CameraFov;
}
