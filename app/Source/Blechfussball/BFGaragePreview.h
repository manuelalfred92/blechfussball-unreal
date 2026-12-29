#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BFGaragePreview.generated.h"

class ABFCarActor; class USceneCaptureComponent2D; class UTextureRenderTarget2D;

// Issue #4 "Garage": eigene 3D-Vorschau des gewaehlten Sichtmodells.
// Wird vom Menue (UBFMenuWidget::ShowGarage) in der Welt gespawnt, steht weit
// ausserhalb der Arena und rendert nur das Auto per SceneCapture in ein
// Render-Target, das die Garage-Seite als Bild anzeigt. Alle Autos sind unlit
// (gebackene Texturen), daher braucht die Vorschau kein Licht.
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
	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }
private:
	UPROPERTY() USceneComponent* Root = nullptr;
	UPROPERTY() USceneCaptureComponent2D* Capture = nullptr;
	UPROPERTY() UTextureRenderTarget2D* RenderTarget = nullptr;
	UPROPERTY() ABFCarActor* PreviewCar = nullptr;
	float YawDeg = 35.f;
	bool bActive = false;
};
