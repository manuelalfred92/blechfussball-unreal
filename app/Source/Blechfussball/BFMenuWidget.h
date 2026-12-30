#pragma once
#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "UObject/NoExportTypes.h"
#include "Blueprint/UserWidget.h"
#include "BFKeyBindings.h"
#include "Input/Events.h"
#include "Input/Reply.h"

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

class UButton; class UTextBlock; class UEditableTextBox; class USlider; class UVerticalBox; class UWidget; class UCanvasPanel; class UPanelWidget; class UBorder; class UImage; class ABFGaragePreview;

UCLASS()
class BLECHFUSSBALL_API UBFMenuWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	// Mausbelegung (Issue #1): Maustasten waehrend der Aufnahme abfangen, bevor
	// ein Klick unter dem Zeiger einen Menue-Button ausloest.
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	void BuildTree();
	void ShowMain();
	void ShowHost();
	void ShowJoin();
	void ShowBots();
	void ShowTraining();
	void ShowControls();
	// bFromPause: "Speichern und zurueck" fuehrt in die Pause (sonst Hauptmenue).
	void ShowSettings(bool bFromPause = false);
	void ShowCameraSettings(); // Einstellungen -> Kamera
	void ShowGraphicsSettings(); // L2: Einstellungen -> Grafik
	// Issue #4: Garage-Seite mit 3D-Vorschau; ReturnTarget 0 = Hauptmenue, 1 = Lobby.
	void ShowGarage(int32 ReturnTarget);
	// Belegung Tastatur (bGamepad=false) oder Controller (bGamepad=true);
	// ReturnTarget: 0 = Einstellungen, 1 = Pause, 2 = Steuerung.
	void ShowKeyPanel(bool bGamepad, int32 ReturnTarget);
	void ShowLobby();
	// Belegungsaufnahme laeuft (naechste Taste/Button/Achse wird der Aktion
	// hinzugefuegt bzw. bei erneutem Druecken entfernt).
	bool IsCapturingKey() const { return CapturingKeyIndex >= 0; }
	// 0 = Tastatur, 1 = Controller, -1 = keine Aufnahme.
	int32 GetCapturingDevice() const { return CapturingKeyIndex >= 0 ? CapturingDevice : -1; }
	// Verarbeitet die gedrueckte Taste/Button (Menue-Widget und Rueckfallebene
	// in ABFPlayerController::Tick). true = verarbeitet.
	bool HandleCapturedKey(const FKey& Pressed);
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
	UPROPERTY() UVerticalBox* CameraPanel = nullptr;
	UPROPERTY() UVerticalBox* GraphicsPanel = nullptr;
	UPROPERTY() UVerticalBox* GaragePanel = nullptr;
	UPROPERTY() UImage* GaragePreviewImage = nullptr;
	UPROPERTY() UTextBlock* GarageNameLabel = nullptr;
	UPROPERTY() ABFGaragePreview* GaragePreviewActor = nullptr;
	UPROPERTY() UVerticalBox* KeysPanel = nullptr;
	UPROPERTY() UVerticalBox* PadKeysPanel = nullptr;
	UPROPERTY() UVerticalBox* ControlsKeyBox = nullptr;
	UPROPERTY() TArray<UTextBlock*> KeyCaptions;
	UPROPERTY() TArray<UTextBlock*> PadKeyCaptions;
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
	UPROPERTY() UTextBlock* DemoLabelBots = nullptr;
	UPROPERTY() UTextBlock* DemoLabelHost = nullptr;
	UPROPERTY() UTextBlock* DemoLabelTraining = nullptr;
	UPROPERTY() UTextBlock* BallLabelBots = nullptr;
	UPROPERTY() UTextBlock* BallLabelHost = nullptr;
	UPROPERTY() UTextBlock* BallLabelTraining = nullptr;
	UPROPERTY() UTextBlock* CarLabelMain = nullptr;
	UPROPERTY() UTextBlock* CarLabelLobby = nullptr;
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
	UPROPERTY() USlider* CamStiffnessSlider = nullptr;
	UPROPERTY() USlider* CamSwivelSlider = nullptr;
	UPROPERTY() USlider* CamTransitionSlider = nullptr;
	UPROPERTY() USlider* NameTagSlider = nullptr;
	UPROPERTY() UTextBlock* MasterVolumeLabel = nullptr;
	UPROPERTY() UTextBlock* SfxVolumeLabel = nullptr;
	UPROPERTY() UTextBlock* MusicVolumeLabel = nullptr;
	UPROPERTY() UTextBlock* CameraDistanceLabel = nullptr;
	UPROPERTY() UTextBlock* CameraHeightLabel = nullptr;
	UPROPERTY() UTextBlock* CameraFovLabel = nullptr;
	UPROPERTY() UTextBlock* CameraAngleLabel = nullptr;
	UPROPERTY() UTextBlock* CameraStiffnessLabel = nullptr;
	UPROPERTY() UTextBlock* CameraSwivelLabel = nullptr;
	UPROPERTY() UTextBlock* CameraTransitionLabel = nullptr;
	UPROPERTY() UTextBlock* CameraShakeLabel = nullptr;
	UPROPERTY() UTextBlock* NameTagLabel = nullptr;
	UPROPERTY() UTextBlock* GraphicsResLabel = nullptr;
	UPROPERTY() UTextBlock* GraphicsFpsLabel = nullptr;
	UPROPERTY() UTextBlock* GraphicsTsrLabel = nullptr;
	UPROPERTY() UTextBlock* GraphicsDetailLabel = nullptr;
	UPROPERTY() UTextBlock* GraphicsRtLabel = nullptr;
	// L2/L8: Auswahl im Grafik-Panel, erst mit "Speichern und zurück" uebernommen.
	int32 PendingScreenRes = 0;
	int32 PendingFpsLimit = 120;
	int32 PendingTsrStage = 0;
	int32 PendingDetail = 2;
	int32 PendingRayTracing = 0;
	// USlider::OnValueChanged (dynamischer Delegate, Bindung in BuildTree).
	UFUNCTION() void HandleSettingsSliderChanged(float Value);
	// P15c: Reentranzschutz, waehrend der Handler den Regler auf den Schritt setzt.
	bool bSnappingSettingsSlider = false;
	bool bPendingCameraShake = false; // Kamera-Panel, erst mit Speichern uebernommen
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
	void RefreshSettingsLabels();
	void RefreshGraphicsLabels();
	// Reglerwert auf den festen Schritt des jeweiligen Reglers runden und
	// auf dessen Bereich klemmen; Anzeige und Speichern nutzen dieselbe
	// Funktion, damit beide uebereinstimmen.
	float SnapSettingsSliderValue(USlider* Slider, float Value) const;
	int32 SettingsReturnTarget = 0; // 0 = Hauptmenue, 1 = Pause
	void RefreshNightLabels();
	void RefreshDemolitionLabels();
	void RefreshBallLabels();
	void RefreshCarLabels();
	void RefreshGarageLabels();
	void CycleGarageModel(int32 Delta);
	void RotateGaragePreview(float DeltaDeg);
	void CloseGaragePreview();
	int32 GarageReturnTarget = 0; // 0 = Hauptmenue, 1 = Lobby
	void RefreshKeyLabels();
	void RefreshControlsList();
	void BeginKeyCapture(bool bGamepad, int32 ActionIndex);
	void CancelKeyCapture();
	void ReturnFromKeyPanel();
	TArray<EBFKeyAction> KeyPanelActions; // Aktionen im Tastatur-Panel
	TArray<EBFKeyAction> PadPanelActions; // Aktionen im Controller-Panel
	int32 KeysReturnTarget = 0;
	int32 CapturingKeyIndex = -1; // Index in KeyPanelActions bzw. PadPanelActions
	int32 CapturingDevice = 0; // 0 = Tastatur, 1 = Controller
	UTextBlock* MakeText(UPanelWidget* Parent, const FString& Label, float Size = 20.f, FLinearColor Col = FLinearColor::White);
	UEditableTextBox* MakeEdit(UPanelWidget* Parent, const FString& Initial, float Width = 340.f);
	UVerticalBox* PanelWithTitle(UWidget* Parent, const FString& Title);
	void SetOnlyVisible(UWidget* Visible);
};
