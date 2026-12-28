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
#include "BFArena.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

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

void ABFCameraPawn::ResetWallFade()
{
	for (int32 i = 0; i < FadeParts.Num(); ++i)
	{
		if (!FadeOriginals[i]) continue;
		if (IsValid(FadeParts[i])) FadeParts[i]->SetMaterial(0, FadeOriginals[i]);
		FadeOriginals[i] = nullptr;
	}
}

void ABFCameraPawn::UpdateWallFade(const FVector& CameraPos, const FVector& CarPos, const FVector& BallPos)
{
	float WallDist = 0.f;
	FVector2D WallNormal;
	BFCameraRig::HorizontalWallFold(FMath::Abs(CameraPos.X), FMath::Abs(CameraPos.Y), WallDist, WallNormal);
	if (WallDist > 0.f)
	{
		ResetWallFade(); // Kamera in der Arena: alle Waende massiv
		return;
	}
	// Teile einmal sammeln; nach einem Neuaufbau der Arena erneut.
	if (FadeParts.Num() == 0 || !IsValid(FadeParts[0]))
	{
		FadeParts.Reset();
		FadeOriginals.Reset();
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("BFWallFade"))) continue;
			FadeParts.Add(It->GetStaticMeshComponent());
			FadeOriginals.Add(nullptr);
		}
	}
	if (!FadeGlass) FadeGlass = BFArena::MakeWallFadeMaterial(GetWorld());
	if (!FadeGlass) return;
	for (int32 i = 0; i < FadeParts.Num(); ++i)
	{
		UStaticMeshComponent* Part = FadeParts[i];
		if (!IsValid(Part)) continue;
		// Engine-Wuerfel: lokal +-50, Skalierung steckt in der Transform. Der
		// Zuschlag (Auto-/Ballgroesse) ist beim Zuruecksetzen groesser, damit
		// ein Teil an der Grenze nicht flackert.
		const FTransform& Xf = Part->GetComponentTransform();
		const FVector Scale = Xf.GetScale3D().ComponentMax(FVector(0.01f));
		const float Pad = FadeOriginals[i] ? 170.f : 120.f;
		const FVector Half = FVector(50.f) + FVector(Pad) / Scale;
		const FBox LocalBox(-Half, Half);
		const FVector Start = Xf.InverseTransformPosition(CameraPos);
		const FVector CarEnd = Xf.InverseTransformPosition(CarPos);
		const FVector BallEnd = Xf.InverseTransformPosition(BallPos);
		const bool bBlocks = FMath::LineBoxIntersection(LocalBox, Start, CarEnd, CarEnd - Start)
			|| FMath::LineBoxIntersection(LocalBox, Start, BallEnd, BallEnd - Start);
		if (bBlocks && !FadeOriginals[i])
		{
			FadeOriginals[i] = Part->GetMaterial(0);
			Part->SetMaterial(0, FadeGlass);
		}
		else if (!bBlocks && FadeOriginals[i])
		{
			Part->SetMaterial(0, FadeOriginals[i]);
			FadeOriginals[i] = nullptr;
		}
	}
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
		ResetWallFade();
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
		CarCamUp = CarCamViewUp = FVector::UpVector;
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
		// P15b (wie im Referenzvideo): Horizont bleibt aufrecht, die Kamera
		// steht an der Wand notfalls draussen und sieht durch sie hindurch.
		UpdateWallFade(Position, Center, BallPos);
		SetCameraRotationFromLook(this, LookDir, FVector::UpVector);
		if (Cam) Cam->FieldOfView = G_BFSettings.CameraFov;
		return;
	}
	ResetWallFade();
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
	// P15b: an der Wand folgt die Kamera der echten Fahrtrichtung (auch
	// senkrecht); auf ebener Fahrbahn bleibt es bei der waagrechten.
	const FQuat CarRot = Car->GetActorQuat();
	const float UpAlpha = 1.f - FMath::Exp(-8.f * DeltaSeconds);
	CarCamUp = BFCameraRig::SmoothUp(CarCamUp, BFCameraRig::EffectiveUp(CarRot.GetUpVector(), Car->bSimGrounded),
		UpAlpha, CarRot.GetRightVector());
	const FVector CamFwd = BFCameraRig::CarCameraForward(CarRot.GetForwardVector(), Fwd, CarCamUp);
	const BFCameraRig::FCarCameraResult Desired = BFCameraRig::ComputeCarCamera(
		Center, CamFwd, G_BFSettings.CameraDistance, G_BFSettings.CameraHeight, CarCamUp, true, G_BFSettings.CameraAngle);
	CarCamViewUp = BFCameraRig::SmoothUp(CarCamViewUp, BFCameraRig::CarCameraViewUp(Desired.ForwardPlane, CarCamUp),
		UpAlpha, CarRot.GetRightVector());
	SetActorLocation(FMath::Lerp(GetActorLocation(), Desired.Position, 1.f - FMath::Exp(-10.f * DeltaSeconds)));
	FVector LookDir = Desired.LookTarget - GetActorLocation();
	if (LookDir.SizeSquared() < 1.f) LookDir = Desired.ForwardPlane;
	// Position lokal an der Wand, Horizont aufrecht (senkrechte Fahrt: s. o.).
	SetCameraRotationFromLook(this, LookDir, CarCamViewUp);
	if (Cam) Cam->FieldOfView = G_BFSettings.CameraFov;
}
