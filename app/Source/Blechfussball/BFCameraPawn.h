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
	float LastCarYawDeg = 0.f; // P7b: letzte horizontale Yaw (Fallback, wenn Vorne vertikal ist)
	// P11-1: geglaetteter Ballkamera-Zustand (Gier, Hoehenwinkel, Abstand).
	BFCameraRig::FBallCameraSmoothed BallCamState;
	bool bLastBallCam = false;
	// P15b Autokamera: geglaettete Hochachse und Bild-oben.
	FVector CarCamUp = FVector::UpVector;
	FVector CarCamViewUp = FVector::UpVector;
private:
	// P15b: Wandteile zwischen Kamera (ausserhalb) und Auto/Ball als Glas.
	void UpdateWallFade(const FVector& CameraPos, const FVector& CarPos, const FVector& BallPos);
	void ResetWallFade();
	// Parallel gefuehrt; Original == nullptr heisst: Teil ist gerade massiv.
	UPROPERTY() TArray<class UStaticMeshComponent*> FadeParts;
	UPROPERTY() TArray<class UMaterialInterface*> FadeOriginals;
	UPROPERTY() class UMaterialInterface* FadeGlass = nullptr;
};
