#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BFCameraRig.h"
#include "BFCameraPawn.generated.h"
class USpringArmComponent; class UCameraComponent;
UCLASS()
class BLECHFUSSBALL_API ABFCameraPawn : public APawn
{
	GENERATED_BODY()
public:
	ABFCameraPawn();
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY() USpringArmComponent* Boom = nullptr;
	UPROPERTY() UCameraComponent* Cam = nullptr;
	FVector MenuOrbitCenter = FVector(0, 0, 400);
	float MenuOrbitAngle = 0.f;

	// P11-1: geglaetteter Ballkamera-Zustand (Gier, Hoehenwinkel, Abstand).
	BFCameraRig::FBallCameraSmoothed BallCamState;
	bool bLastBallCam = false;
	// P16 Autokamera: Richtung, Hochachse, Abstand relativ zum Auto.
	BFCameraRig::FCarCameraState CarCamState;
private:
	bool bCamLive = false;      // im letzten Bild lief die Spielkamera (nicht Menue)
	FVector LastCenter = FVector::ZeroVector;
	FVector LastOffset = FVector::ZeroVector; // Kamera relativ zum Auto (ohne Wackeln)
	FRotator LastRot = FRotator::ZeroRotator;
	float SpeedSmooth = 0.f;
	FVector2D Swivel = FVector2D::ZeroVector; // Grad (Gier, Hoehe)
	// Uebergang nach dem Wechsel Ball-/Autokamera (1 = fertig).
	float TransitionAlpha = 1.f;
	FVector TransitionOffset = FVector::ZeroVector;
	FRotator TransitionRot = FRotator::ZeroRotator;
	// Kamerawackeln (Einstellung): Staerke 0..1 aus Tempospruengen.
	float ShakeTrauma = 0.f;
	float ShakeTime = 0.f;
	FVector ShakeCarVel = FVector::ZeroVector;
	FVector ShakeBallVel = FVector::ZeroVector;
	FRotator UpdateShake(const class ABFCarActor* Car, const class ABFBallActor* Ball, bool bReset, float DeltaSeconds);
	// P15b: Wandteile zwischen Kamera (ausserhalb) und Auto/Ball als Glas.
	void UpdateWallFade(const FVector& CameraPos, const FVector& CarPos, const FVector& BallPos);
	void ResetWallFade();
	// Parallel gefuehrt; Original == nullptr heisst: Teil ist gerade massiv.
	UPROPERTY() TArray<class UStaticMeshComponent*> FadeParts;
	UPROPERTY() TArray<class UMaterialInterface*> FadeOriginals;
	UPROPERTY() class UMaterialInterface* FadeGlass = nullptr;
};
