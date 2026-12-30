#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BFGaragePreview.generated.h"

class ABFCarActor; class UPointLightComponent; class URectLightComponent; class USceneCaptureComponent2D; class UTextureRenderTarget2D;

// Issue #4 "Garage": eigene 3D-Vorschau des gewaehlten Sichtmodells.
// Wird vom Menue (UBFMenuWidget::ShowGarage) in der Welt gespawnt, steht weit
// ausserhalb der Arena und rendert nur das Auto per SceneCapture in ein
// Render-Target, das die Garage-Seite als Bild anzeigt. Die Katalogautos sind
// beleuchtet (M_CarPBR); Punktlichter und Leuchtflaechen machen die Vorschau
// unabhaengig vom Tag-/Nachtlicht der Arena.
UCLASS()
class BLECHFUSSBALL_API ABFGaragePreview : public AActor
{
	GENERATED_BODY()
public:
	ABFGaragePreview();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void SetPreviewModel(int32 Model);
	void SetPreviewActive(bool bActive);
	void RotateBy(float DeltaDeg);
	// Pruefansicht (-autoshot -bf.ShotGarage): Winkel und Team fest, Bild als PNG.
	void SetPreviewPose(int32 Model, int32 InTeam, float InYawDeg);
	void ExportPreview(const FString& Dir, const FString& FileName);
	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }
private:
	UPROPERTY() USceneComponent* Root = nullptr;
	UPROPERTY() USceneCaptureComponent2D* Capture = nullptr;
	UPROPERTY() UPointLightComponent* KeyLight = nullptr;
	UPROPERTY() UPointLightComponent* RimLight = nullptr;
	// Grosse Leuchtflaechen: Metalliclack zeigt fast nur Spiegelungen.
	UPROPERTY() TArray<URectLightComponent*> Softboxes;
	UPROPERTY() UTextureRenderTarget2D* RenderTarget = nullptr;
	UPROPERTY() ABFCarActor* PreviewCar = nullptr;
	float YawDeg = 35.f;
	bool bActive = false;
};
