#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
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
};
