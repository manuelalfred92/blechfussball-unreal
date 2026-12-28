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
		bCamLive = false;
		return;
	}
	// P11-2: Orbitzentrum ist der ruhige Punkt angezeigte SimPos +
	// (0,0,23,69) in Welt-Hochachse (GetOrbitCenter), modusabhaengig aus
	// der angezeigten (interpolierten) Actor-Lage zurueckgerechnet - nicht
	// die Modellmitte, sonst wackelt die Kamera bei Flips.
	const FVector Center = Car->GetOrbitCenter();
	ABFBallActor* Ball = PC->LocalBall();
	const bool bBall = PC->bBallCam && Ball != nullptr;
	// Spielbeginn oder Versetzen (Anstoss, Respawn, Reset): ohne Schleppe neu ansetzen.
	const bool bFresh = !bCamLive || FVector::DistSquared(Center, LastCenter) > FMath::Square(500.f);
	if (bFresh)
	{
		BallCamState.bValid = CarCamState.bValid = false;
		TransitionAlpha = 1.f;
		SpeedSmooth = 0.f;
	}
	else if (bBall != bLastBallCam)
	{
		BallCamState.bValid = CarCamState.bValid = false;
		TransitionAlpha = 0.f;
		TransitionOffset = LastOffset;
		TransitionRot = LastRot;
	}
	bLastBallCam = bBall;
	bCamLive = true;
	LastCenter = Center;

	SpeedSmooth = FMath::Lerp(SpeedSmooth, (float)Car->SimVel.Size(), 1.f - FMath::Exp(-3.f * DeltaSeconds));
	const float Scale = BFCameraRig::StiffnessScale(G_BFSettings.CameraStiffness, SpeedSmooth);
	const float Distance = G_BFSettings.CameraDistance * Scale;
	const float Height = G_BFSettings.CameraHeight * Scale;

	BFCameraRig::FCameraPose Pose;
	if (bBall)
	{
		// P11-1 Ballkamera (BFCameraRig): Ziel aus Orbitzentrum und
		// (interpolierter) Ballposition, dann Gier, Hoehenwinkel und
		// Abstand einzeln glaetten und Position UND Blick daraus bilden.
		const FVector BallPos = Ball->GetActorLocation();
		const float Aspect = ViewportAspect(PC);
		const BFCameraRig::FBallCameraResult Desired = BFCameraRig::ComputeBallCamera(
			Center, BallPos, Distance, Height, G_BFSettings.CameraFov, Aspect,
			Car->GetActorQuat().GetUpVector(), Car->bSimGrounded, G_BFSettings.CameraAngle);
		// Gier halten, wenn der Ball waagrecht weniger als 150 uu entfernt ist.
		BFCameraRig::SmoothBallCamera(BallCamState, Desired, DeltaSeconds, Desired.HorizontalDist < 150.f);
		Pose.Focus = Desired.Focus;
		Pose.Position = BFCameraRig::SmoothedCameraPosition(Desired.Focus, BallCamState);
		Pose.LookDir = BFCameraRig::ComputeClampedLookDirection(Pose.Position, Center, BallPos, G_BFSettings.CameraFov, Aspect);
	}
	else
	{
		Pose = BFCameraRig::UpdateCarCamera(CarCamState, Center, Car->GetActorQuat(), Car->SimAngVel,
			Car->bSimGrounded, Distance, Height, G_BFSettings.CameraAngle, DeltaSeconds);
	}

	// Rechter Stick schwenkt; losgelassen kehrt die Kamera zurueck.
	const FVector2D Stick = PC->CameraStick();
	const FVector2D SwivelTarget(Stick.X * BFCameraRig::SwivelMaxYawDeg, Stick.Y * BFCameraRig::SwivelMaxPitchDeg);
	Swivel = bFresh ? FVector2D::ZeroVector
		: FMath::Lerp(Swivel, SwivelTarget, 1.f - FMath::Exp(-1.5f * G_BFSettings.CameraSwivelSpeed * DeltaSeconds));
	BFCameraRig::ApplySwivel(Pose, Swivel.X, Swivel.Y, bBall);

	FVector Position = Pose.Position;
	FRotator Rot = BFCameraRig::CameraRotationFromLook(Pose.LookDir, Pose.ViewUp);
	if (TransitionAlpha < 1.f)
	{
		TransitionAlpha = FMath::Min(1.f, TransitionAlpha + DeltaSeconds * G_BFSettings.CameraTransitionSpeed / 0.45f);
		const float A = FMath::SmoothStep(0.f, 1.f, TransitionAlpha);
		const FVector Blend = Center + BFCameraRig::BlendOrbit(TransitionOffset, Position - Center, A);
		Position = BFCameraRig::InsideBallCamVolume(Blend, Pose.Focus) ? Blend : BFCameraRig::ClampToInterior(Blend);
		Rot = TransitionRot + (Rot - TransitionRot).GetNormalized() * A;
	}
	LastOffset = Position - Center;
	LastRot = Rot;

	// P15b: Die Ballkamera steht an der Wand notfalls draussen und sieht
	// hindurch; die Autokamera nur noch waehrend des Uebergangs.
	if (Ball && (bBall || TransitionAlpha < 1.f)) UpdateWallFade(Position, Center, Ball->GetActorLocation());
	else ResetWallFade();
	SetActorLocation(Position);
	const FRotator Shake = UpdateShake(Car, Ball, bFresh, DeltaSeconds);
	if (Boom) Boom->SetRelativeRotation(Rot + Shake);
	if (Cam) Cam->FieldOfView = G_BFSettings.CameraFov;
}

// Harte Landung, Zusammenstoss oder Balltreffer: kurzes, abklingendes Wackeln
// nur der Blickrichtung (hoechstens 1,5 Grad). Aus = exakt Null.
FRotator ABFCameraPawn::UpdateShake(const ABFCarActor* Car, const ABFBallActor* Ball, bool bReset, float DeltaSeconds)
{
	const FVector CarVel = Car->SimVel;
	const FVector BallVel = Ball ? Ball->SimVel : FVector::ZeroVector;
	const float CarJump = (float)(CarVel - ShakeCarVel).Size();
	const float BallJump = Ball && FVector::DistSquared(Ball->GetActorLocation(), Car->GetActorLocation()) < FMath::Square(350.f)
		? (float)(BallVel - ShakeBallVel).Size() : 0.f;
	ShakeCarVel = CarVel;
	ShakeBallVel = BallVel;
	if (bReset || !G_BFSettings.bCameraShake) { ShakeTrauma = 0.f; return FRotator::ZeroRotator; }
	// Schwelle ueber Boost und Flip-Impuls (500 uu/s).
	const float Hit = FMath::Max(CarJump, BallJump);
	if (Hit > 600.f) ShakeTrauma = FMath::Min(1.f, ShakeTrauma + Hit / 2500.f);
	ShakeTrauma = FMath::Max(0.f, ShakeTrauma - 2.5f * DeltaSeconds);
	ShakeTime += DeltaSeconds;
	const float Amp = 1.5f * ShakeTrauma * ShakeTrauma;
	return FRotator(Amp * FMath::Sin(ShakeTime * 71.f), Amp * FMath::Sin(ShakeTime * 53.f + 1.3f), 0.f);
}
