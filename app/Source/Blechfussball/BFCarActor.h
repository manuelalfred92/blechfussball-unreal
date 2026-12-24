#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/TextRenderComponent.h"
#include "BFCarActor.generated.h"

UCLASS()
class BLECHFUSSBALL_API ABFCarActor : public AActor
{
	GENERATED_BODY()
public:
	ABFCarActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) int32 Slot = -1;
	UPROPERTY(Replicated) int32 Team = 0;
	UPROPERTY(Replicated) FVector SimPos = FVector::ZeroVector;
	UPROPERTY(Replicated) FVector SimVel = FVector::ZeroVector;
	UPROPERTY(Replicated) float SimYaw = 0.f;
	UPROPERTY(Replicated) float SimPitch = 0.f;
	UPROPERTY(Replicated) float SimRoll = 0.f;
	UPROPERTY(Replicated) float SimBoost = 33.3f;
	UPROPERTY(Replicated) bool bSimActive = true;
	UPROPERTY(Replicated) bool bSimGrounded = true;
	UPROPERTY(Replicated) bool bSimSupersonic = false;
	UPROPERTY(Replicated) bool bSimBoosting = false;
	UPROPERTY(Replicated) float SimRespawnTimer = 0.f;
	UPROPERTY() FString PlayerNameText;
	UPROPERTY() UStaticMeshComponent* BodyMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* CabinMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* WheelFL = nullptr;
	UPROPERTY() UStaticMeshComponent* WheelFR = nullptr;
	UPROPERTY() UStaticMeshComponent* WheelRL = nullptr;
	UPROPERTY() UStaticMeshComponent* WheelRR = nullptr;
	UPROPERTY() UStaticMeshComponent* SpoilerMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* FrontBumper = nullptr;
	UPROPERTY() UStaticMeshComponent* RearBumper = nullptr;
	UPROPERTY() UStaticMeshComponent* FlameMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* HubFL = nullptr;
	UPROPERTY() UStaticMeshComponent* HubFR = nullptr;
	UPROPERTY() UStaticMeshComponent* HubRL = nullptr;
	UPROPERTY() UStaticMeshComponent* HubRR = nullptr;
	UPROPERTY() UTextRenderComponent* NameTag = nullptr;
	float WheelSpinRad = 0.f;
	void SetSimState(const FVector& Pos, const FVector& Vel, float Yaw, float Pitch, float Roll, float Boost, bool Active, bool Grounded, bool Supersonic, bool Boosting, float RespawnTimer);
	void SetTeamVisual(int32 InTeam);
};
