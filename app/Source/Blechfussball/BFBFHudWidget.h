#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/TextBlock.h"
#include "Widgets/SWidget.h"
#include "BFBFHudWidget.generated.h"
class UTextBlock; class UProgressBar; class UWidget; class UVerticalBox;
UCLASS()
class BLECHFUSSBALL_API UBFBFHudWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void BuildTree();
	UPROPERTY() class UCanvasPanel* RootCanvas = nullptr;
	UPROPERTY() UTextBlock* ScoreText = nullptr;
	UPROPERTY() UTextBlock* TimeText = nullptr;
	UPROPERTY() UTextBlock* BoostText = nullptr;
	UPROPERTY() UTextBlock* SpeedText = nullptr;
	UPROPERTY() UTextBlock* BannerText = nullptr;
	UPROPERTY() UTextBlock* InfoText = nullptr;
	UPROPERTY() UProgressBar* BoostBar = nullptr;
	UPROPERTY() UVerticalBox* PlayerListWidget = nullptr;
	UPROPERTY() UTextBlock* PlayerListText = nullptr;
	UPROPERTY() UTextBlock* TitleText = nullptr;
	void SetVisible(bool bVisible);
	void UpdateHud();
	void PlayUiSound();
private:
	bool bTreeBuilt = false;
};
