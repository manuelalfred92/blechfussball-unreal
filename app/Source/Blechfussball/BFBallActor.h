#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BFBallActor.generated.h"

UCLASS()
class BLECHFUSSBALL_API ABFBallActor : public AActor
{
	GENERATED_BODY()
public:
	ABFBallActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) FVector SimPos = FVector(0, 0, 91.25f);
	UPROPERTY(Replicated) FVector SimVel = FVector::ZeroVector;
	UPROPERTY() UStaticMeshComponent* BallMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* BandMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* Band2Mesh = nullptr;
	void SetSimState(const FVector& Pos, const FVector& Vel);
};
