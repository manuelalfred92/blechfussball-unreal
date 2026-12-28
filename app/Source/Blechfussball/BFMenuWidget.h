#pragma once
#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "UObject/NoExportTypes.h"
#include "Blueprint/UserWidget.h"

#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/VerticalBox.h"
#include "Widgets/SWidget.h"
#include "BFMenuWidget.generated.h"

UCLASS()
class BLECHFUSSBALL_API UBFButtonHandler : public UObject
{
	GENERATED_BODY()
public:
	TFunction<void()> Callback;
	UFUNCTION() void HandleClick() { if (Callback) Callback(); }
};

class UButton; class UTextBlock; class UEditableTextBox; class USlider; class UVerticalBox; class UWidget; class UCanvasPanel; class UPanelWidget; class UBorder;

UCLASS()
class BLECHFUSSBALL_API UBFMenuWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void BuildTree();
	void ShowMain();
	void ShowHost();
	void ShowJoin();
	void ShowBots();
	void ShowTraining();
	void ShowControls();
	void ShowSettings();
	void ShowLobby();
	void ShowPause(bool bShow);
	void ShowResults(bool bShow);
	void HideAll();
	void RefreshLobby();
	void SetStatus(const FString& Text);
	void SetMenuEnabled(bool bEnabled);
	UPROPERTY() class UCanvasPanel* RootCanvas = nullptr;
	UPROPERTY() UVerticalBox* MainPanel = nullptr;
	UPROPERTY() UVerticalBox* HostPanel = nullptr;
	UPROPERTY() UVerticalBox* JoinPanel = nullptr;
	UPROPERTY() UVerticalBox* BotsPanel = nullptr;
	UPROPERTY() UVerticalBox* TrainingPanel = nullptr;
	UPROPERTY() UVerticalBox* ControlsPanel = nullptr;
	UPROPERTY() UVerticalBox* SettingsPanel = nullptr;
	UPROPERTY() UVerticalBox* LobbyPanel = nullptr;
	UPROPERTY() UVerticalBox* PausePanel = nullptr;
	UPROPERTY() UVerticalBox* ResultsPanel = nullptr;
	UPROPERTY() UEditableTextBox* NameEdit = nullptr;
	UPROPERTY() UEditableTextBox* HostSessionEdit = nullptr;
	UPROPERTY() UEditableTextBox* HostPortEdit = nullptr;
	UPROPERTY() UEditableTextBox* HostPasswordEdit = nullptr;
	UPROPERTY() UEditableTextBox* JoinAddressEdit = nullptr;
	UPROPERTY() UEditableTextBox* JoinPortEdit = nullptr;
	UPROPERTY() UEditableTextBox* JoinPasswordEdit = nullptr;
	UPROPERTY() UEditableTextBox* JoinNameEdit = nullptr;
	UPROPERTY() UTextBlock* StatusText = nullptr;
	UPROPERTY() UTextBlock* LobbyInfoText = nullptr;
	UPROPERTY() UTextBlock* ResultsText = nullptr;
	UPROPERTY() UTextBlock* DevModeLabel = nullptr;
	UPROPERTY() UTextBlock* NightLabelPause = nullptr;
	UPROPERTY() UTextBlock* NightLabelSettings = nullptr;
	UPROPERTY() UVerticalBox* LobbyListBox = nullptr;
	UPROPERTY() UButton* StartMatchButton = nullptr;
	UPROPERTY() UButton* ReadyButton = nullptr;
	UPROPERTY() UButton* SwitchTeamButton = nullptr;
	UPROPERTY() UButton* LeaveButton = nullptr;
	UPROPERTY() UButton* KickButton = nullptr;
	UPROPERTY() USlider* MasterSlider = nullptr;
	UPROPERTY() USlider* SfxSlider = nullptr;
	UPROPERTY() USlider* MusicSlider = nullptr;
	UPROPERTY() USlider* CamDistSlider = nullptr;
	UPROPERTY() USlider* CamHeightSlider = nullptr;
	UPROPERTY() USlider* FovSlider = nullptr;
	UPROPERTY() USlider* CamAngleSlider = nullptr;
	int32 SelectedFormat = 2;
	int32 SelectedDifficulty = 1;
	int32 SelectedTraining = 0;
	int32 KickTargetSlot = -1;
private:
	bool bTreeBuilt = false;
	// Parallele Listen: PanelBoxes[i] liegt in PanelBackdrops[i] (Reihenfolge = Erzeugung).
	TArray<UVerticalBox*> PanelBoxes;
	TArray<UBorder*> PanelBackdrops;
	UPROPERTY() TArray<UBFButtonHandler*> ButtonHandlers;
	UButton* MakeButton(UPanelWidget* Parent, const FString& Label, TFunction<void()> Handler, float Width = 340.f, UTextBlock** OutLabel = nullptr);
	void RefreshDevModeLabel();
	void RefreshNightLabels();
	UTextBlock* MakeText(UPanelWidget* Parent, const FString& Label, float Size = 20.f, FLinearColor Col = FLinearColor::White);
	UEditableTextBox* MakeEdit(UPanelWidget* Parent, const FString& Initial, float Width = 340.f);
	UVerticalBox* PanelWithTitle(UWidget* Parent, const FString& Title);
	void SetOnlyVisible(UWidget* Visible);
};
