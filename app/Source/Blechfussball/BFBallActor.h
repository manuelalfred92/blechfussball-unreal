#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BFRenderInterp.h"
#include "BFBallActor.generated.h"

class UProceduralMeshComponent;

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
	// P7b: Orientierung + Winkelgeschwindigkeit (repliziert).
	UPROPERTY(Replicated) FQuat SimRot = FQuat::Identity;
	UPROPERTY(Replicated) FVector SimAngVel = FVector::ZeroVector;
	UPROPERTY() UStaticMeshComponent* BallMesh = nullptr;
	// Zwei Sichtmodelle (nur Optik): Blechball (Code, BFBallMesh.h) und
	// Lederball "Dirty Football" (Poly Haven, CC0). Welcher gilt, bestimmt der
	// Host (ABFGameState::BallStyle).
	UPROPERTY() UProceduralMeshComponent* BlechMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* LeatherMesh = nullptr;
	int32 ShownStyle = -1;
	void ApplyStyle(int32 Style);
	// P8: bf.ShowHitbox als gruenefarbene Aequatorringe (Radius
	// BallRadius + 6) statt DrawDebug-Sphaere - siehe BFDebug.h.
	UPROPERTY() TArray<UStaticMeshComponent*> DebugBallRings;
	void SetSimState(const FVector& Pos, const FVector& Vel);
	void SetSimState(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel);
	// Standalone/Listen-Host: Anzeige zwischen den letzten zwei Sim-Schritten.
	void ApplyRenderAlpha(float Alpha);
	FBFRenderInterp RenderInterp;
};
