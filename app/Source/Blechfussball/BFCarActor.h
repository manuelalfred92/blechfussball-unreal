#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/TextRenderComponent.h"
#include "BFRenderInterp.h"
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
	UPROPERTY(ReplicatedUsing = OnRep_Team) int32 Team = 0;
	// Gewaehltes Sichtmodell (BFCarCatalog.h); 0 = Standard-Auto.
	UPROPERTY(ReplicatedUsing = OnRep_CarModel) int32 CarModel = 0;
	UPROPERTY(Replicated) FVector SimPos = FVector::ZeroVector;
	UPROPERTY(Replicated) FVector SimVel = FVector::ZeroVector;
	// P7b/Fund 8: nur die volle Orientierung + Winkelgeschwindigkeit
	// (repliziert). SimYaw/SimPitch/SimRoll entfallen - alles ableitet
	// sich aus SimRot (Kamera-Heading, Radrotation um die Querachse).
	UPROPERTY(Replicated) FQuat SimRot = FQuat::Identity;
	UPROPERTY(Replicated) FVector SimAngVel = FVector::ZeroVector;
	UPROPERTY(Replicated) float SimBoost = 33.3f;
	UPROPERTY(Replicated) bool bSimActive = true;
	UPROPERTY(Replicated) bool bSimGrounded = true;
	UPROPERTY(Replicated) bool bSimSupersonic = false;
	UPROPERTY(Replicated) bool bSimBoosting = false;
	UPROPERTY(Replicated) float SimRespawnTimer = 0.f;
	UPROPERTY() FString PlayerNameText;
	// Unskalierter Root: alle Kinder haengen hier (nicht am skalierten
	// Sichtmodell), damit ihre lokalen Transforms echte Fahrzeug-Koordinaten
	// sind. P11-2: Modus 1 (-bf.CarPivot=1, Standard) - Actor-Ursprung ist
	// die angezeigte SimPos und dreht mit der angezeigten SimRot; das
	// Nutzer-Sichtmodell (bf_car_user.obj, BBox-Mitte (0,0,0)) traegt den
	// lokalen Versatz CarVisualOffset = (13,876, 0, 23,69), die
	// Komponenten stehen auf Skala 1. Modus 0: Actor-Ursprung Sichtmitte
	// (SimPos + (0,0,23,69) in der Welt-Hochachse), Kinder ohne Versatz.
	// Debug-Overlays (Hitbox/Raeder) stehen in echten Sim-Lokal-Werten
	// (Modus 1 ohne Ausgleich, Modus 0 gegen die Sichtmitte zurueckversetzt).
	UPROPERTY() USceneComponent* Root = nullptr;
	// Sichtmodell aller Autos (auch Standard Index 0) sind importierte
	// Static Meshes aus /Game/Cars/Pack/<id> (Material M_CarPBR).
	// Katalog-Autos: importierte Static Meshes (/Game/Cars/Pack/<id>).
	UPROPERTY() UStaticMeshComponent* PackBody = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> PackWheels; // FL, FR, RL, RR
	float PackSpinRad = 0.f;
	bool bUsesPackModel = false;
	UPROPERTY() UStaticMeshComponent* FlameMesh = nullptr;
	UPROPERTY() UTextRenderComponent* NameTag = nullptr;
	// P8: bf.ShowHitbox als sichtbare Komponenten (statt DrawDebug*): 12
	// gelbe Kantenbalken der aktiven Box, 4 cyanfarbene Rad-Zylinder und
	// Backend-Text (nur Slot 0). Kinder vom unskalierten Root, daher in
	// echten Fahrzeug-Lokal-Koordinaten (Actor = Pos).
	UPROPERTY() TArray<UStaticMeshComponent*> DebugHitboxEdges;
	UPROPERTY() TArray<UStaticMeshComponent*> DebugWheels;
	UPROPERTY() UTextRenderComponent* DebugBackendText = nullptr;
	UFUNCTION() void OnRep_Team();
	UFUNCTION() void OnRep_CarModel();
	void ApplyCarModel();
	void UpdateCarDebug();
	void SetSimState(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel, float Boost, bool Active, bool Grounded, bool Supersonic, bool Boosting, float RespawnTimer);
	// Angezeigte SimPos (aus Actor-Position/Rotation zurueckgerechnet,
	// modusabhaengig) und ruhiges Kamera-Orbitzentrum SimPos + (0,0,23,69)
	// in Welt-Hochachse (P11-1/P11-2: nicht die Modellmitte).
	FVector GetDisplayedSimPos() const;
	FVector GetOrbitCenter() const;
	// Sicht-Kinder (NameTag, Flamme, DebugBackendText) auf den
	// modusabhaengigen lokalen Versatz setzen.
	void ApplyVisualChildOffsets(bool bNewPivot);
	// Issue #3: Namensschild-Groesse aus G_BFSettings.NameTagScale anwenden.
	void ApplyNameTagStyle();
	// Issue #4 Garage: Sichtmodell wechseln (auch Standard 0 nach Katalogauto).
	void SetPreviewModel(int32 Model);
	// Standalone/Listen-Host: Anzeige zwischen den letzten zwei Sim-Schritten.
	void ApplyRenderAlpha(float Alpha);
	void SetTeamVisual(int32 InTeam);
	FBFRenderInterp RenderInterp;
};
