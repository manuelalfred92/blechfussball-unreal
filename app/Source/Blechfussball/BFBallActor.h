#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BFRenderInterp.h"
#include "BFBallActor.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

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
	UPROPERTY() UStaticMeshComponent* BandMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* Band2Mesh = nullptr;
	// P12k: Sichtmodell "Simple soccer football" (Smirnoff Alexander, Nutzer-ZIP):
	// ProzeduralMesh mit zwei Sektionen (weiss/schwarz) und Texturmateralien.
	UPROPERTY() UProceduralMeshComponent* CustomBallMesh = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* BallMatWhite = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* BallMatBlack = nullptr;
	// P8: bf.ShowHitbox als gruenefarbene Aequatorringe (Radius
	// BallRadius + 6) statt DrawDebug-Sphaere - siehe BFDebug.h.
	UPROPERTY() TArray<UStaticMeshComponent*> DebugBallRings;
	void SetSimState(const FVector& Pos, const FVector& Vel);
	void SetSimState(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel);
	// Standalone/Listen-Host: Anzeige zwischen den letzten zwei Sim-Schritten.
	void ApplyRenderAlpha(float Alpha);
	FBFRenderInterp RenderInterp;
};
