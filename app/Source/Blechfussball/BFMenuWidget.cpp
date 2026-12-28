#include "BFMenuWidget.h"
#include "BFDebug.h"
#include "BFPlayerController.h"
#include "BFGameMode.h"
#include "BFGameState.h"
#include "Engine/World.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Slider.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/Border.h"
#include "Blueprint/WidgetTree.h"
#include "BFPlayerState.h"
#include "BFSettings.h"

static ABFPlayerController* PCOf(UBFMenuWidget* W)
{
	if (!W) return nullptr;
	if (ABFPlayerController* PC = Cast<ABFPlayerController>(W->GetOwningPlayer())) return PC;
	if (UWorld* World = W->GetWorld()) return Cast<ABFPlayerController>(World->GetFirstPlayerController());
	return nullptr;
}

void UBFMenuWidget::BuildTree()
{
	// RebuildWidget kann vor Initialize() laufen (WidgetTree noch null).
	if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	// Fuer die Tastenaufnahme (NativeOnKeyDown) muss das Menue-Widget
	// Tasten-Fokus annehmen koennen; SetIsFocusable wirkt nur vor dem
	// ersten Slate-Aufbau (RebuildWidget ruft BuildTree vor Super auf).
	SetIsFocusable(true);
	RootCanvas = NewObject<UCanvasPanel>(this);
	WidgetTree->RootWidget = RootCanvas;
	RootCanvas->SetVisibility(ESlateVisibility::Visible);

	auto MakePanel = [&](const FString& Title) -> UVerticalBox*
	{
		// Dunkelblaues Panel (UBorder) mit Cyan-/Gold-Akzenten; die eigentlichen
		// Inhalte liegen in einer inneren VerticalBox (Border fasst nur ein Kind).
		UBorder* Frame = NewObject<UBorder>(this);
		Frame->SetBrushColor(FLinearColor(0.02f, 0.05f, 0.12f, 0.93f));
		Frame->SetPadding(FMargin(26.f, 22.f, 26.f, 22.f));
		RootCanvas->AddChild(Frame);
		if (auto* CSlot = Cast<UCanvasPanelSlot>(Frame->Slot))
		{
			// Kompakt: Hoehe/Breite aus dem Inhalt statt fester 696px-Hoehe,
			// sonst Leerrraum am Panelende (bes. Pause/Ergebnis/Training).
			CSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			CSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			CSlot->SetAutoSize(true);
		}
		UVerticalBox* P = NewObject<UVerticalBox>(this);
		Frame->AddChild(P);
		PanelBoxes.Add(P);
		PanelBackdrops.Add(Frame);
		MakeText(P, TEXT("BLECHFUSSBALL"), 24.f, FLinearColor(0.35f, 0.9f, 1.0f));
		MakeText(P, Title, 30.f, FLinearColor(1.f, 0.85f, 0.3f));
		return P;
	};

	auto ToggleNight = [this]()
	{
		G_BFSettings.bNightMode = !BFResolveNightMode();
		G_BFSettings.Save();
		if (auto* PC = PCOf(this)) PC->ApplyArenaLighting();
		RefreshNightLabels();
	};

	// --- Hauptmenue ---
	MainPanel = MakePanel(TEXT("HAUPTMENÜ"));
	NameEdit = MakeEdit(MainPanel, G_BFSettings.PlayerName);
	NameEdit->SetHintText(FText::FromString(TEXT("Spielername")));
	MakeButton(MainPanel, TEXT("Spiel hosten"), [this](){ ShowHost(); });
	MakeButton(MainPanel, TEXT("Spiel beitreten"), [this](){ ShowJoin(); });
	MakeButton(MainPanel, TEXT("Gegen Bots"), [this](){ ShowBots(); });
	MakeButton(MainPanel, TEXT("Training"), [this](){ ShowTraining(); });
	MakeButton(MainPanel, TEXT("Steuerung"), [this](){ ShowControls(); });
	MakeButton(MainPanel, TEXT("Einstellungen"), [this](){ ShowSettings(); });
	MakeButton(MainPanel, TEXT("Spiel beenden"), [this](){ if (auto* PC = PCOf(this)) PC->QuitFromMenu(); });

	// --- Hosten ---
	HostPanel = MakePanel(TEXT("SPIEL HOSTEN"));
	HostSessionEdit = MakeEdit(HostPanel, TEXT("Blechfussball Arena"));
	MakeText(HostPanel, TEXT("Format:"), 18.f);
	for (int32 F : {1, 2, 3, 4})
	{
		const int32 Format = F;
		MakeButton(HostPanel, FString::Printf(TEXT("%dv%d"), Format, Format), [this, Format](){ SelectedFormat = Format; SetStatus(FString::Printf(TEXT("Format: %dv%d"), Format, Format)); }, 200.f);
	}
	HostPortEdit = MakeEdit(HostPanel, TEXT("7777"));
	HostPasswordEdit = MakeEdit(HostPanel, TEXT(""));
	MakeButton(HostPanel, TEXT("Spiel hosten"), [this](){ if (auto* PC = PCOf(this)) { G_BFSettings.PlayerName = NameEdit->GetText().ToString(); PC->StartHosting(); } });
	MakeButton(HostPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Beitreten ---
	JoinPanel = MakePanel(TEXT("SPIEL BEITRETEN"));
	JoinNameEdit = MakeEdit(JoinPanel, G_BFSettings.PlayerName);
	JoinAddressEdit = MakeEdit(JoinPanel, TEXT("127.0.0.1"));
	JoinPortEdit = MakeEdit(JoinPanel, TEXT("7777"));
	JoinPasswordEdit = MakeEdit(JoinPanel, TEXT(""));
	MakeButton(JoinPanel, TEXT("Beitreten"), [this](){ if (auto* PC = PCOf(this)) { G_BFSettings.PlayerName = JoinNameEdit->GetText().ToString(); PC->StartJoining(); } });
	MakeButton(JoinPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Bots ---
	BotsPanel = MakePanel(TEXT("GEGEN BOTS"));
	for (int32 F : {1, 2, 3, 4})
	{
		const int32 Format = F;
		MakeButton(BotsPanel, FString::Printf(TEXT("%dv%d"), Format, Format), [this, Format](){ SelectedFormat = Format; SetStatus(FString::Printf(TEXT("Format: %dv%d"), Format, Format)); }, 200.f);
	}
	MakeButton(BotsPanel, TEXT("Schwierigkeit: Leicht"), [this](){ SelectedDifficulty = 0; SetStatus(TEXT("Schwierigkeit: Leicht")); });
	MakeButton(BotsPanel, TEXT("Schwierigkeit: Normal"), [this](){ SelectedDifficulty = 1; SetStatus(TEXT("Schwierigkeit: Normal")); });
	MakeButton(BotsPanel, TEXT("Schwierigkeit: Schwer"), [this](){ SelectedDifficulty = 2; SetStatus(TEXT("Schwierigkeit: Schwer")); });
	MakeButton(BotsPanel, TEXT("Match starten"), [this](){ if (auto* PC = PCOf(this)) PC->StartBotMatch(); });
	MakeButton(BotsPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Training ---
	TrainingPanel = MakePanel(TEXT("TRAINING"));
	MakeButton(TrainingPanel, TEXT("Freies Training"), [this](){ SelectedTraining = 0; if (auto* PC = PCOf(this)) PC->StartTraining(); });
	MakeButton(TrainingPanel, TEXT("Schusstraining"), [this](){ SelectedTraining = 1; if (auto* PC = PCOf(this)) PC->StartTraining(); });
	MakeButton(TrainingPanel, TEXT("Flankentraining"), [this](){ SelectedTraining = 2; if (auto* PC = PCOf(this)) PC->StartTraining(); });
	MakeButton(TrainingPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Steuerung ---
	// Tastaturzeilen werden aus der aktuellen Tastenbelegung erzeugt
	// (RefreshControlsList), damit die Liste nach Aenderungen stimmt.
	ControlsPanel = MakePanel(TEXT("STEUERUNG"));
	ControlsKeyBox = NewObject<UVerticalBox>(this);
	ControlsPanel->AddChild(ControlsKeyBox);
	MakeText(ControlsPanel, TEXT("Esc: Spielmenü (fest)"), 18.f);
	MakeText(ControlsPanel, TEXT("Air-Roll wirkt nur in der Luft."), 18.f);
	MakeText(ControlsPanel, TEXT("Gamepad: LT/RT Gas/Bremse, linker Stick lenken,"), 18.f);
	MakeText(ControlsPanel, TEXT("A Sprung, B Boost, X Powerslide, Y Ballkamera,"), 18.f);
	MakeText(ControlsPanel, TEXT("Rechter Stick Air Roll, Start Menü"), 18.f);
	MakeButton(ControlsPanel, TEXT("Tastenbelegung ändern"), [this](){ ShowKeys(2); });
	MakeButton(ControlsPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Einstellungen ---
	SettingsPanel = MakePanel(TEXT("EINSTELLUNGEN"));
	MakeText(SettingsPanel, TEXT("Hauptlautstärke"), 18.f);
	MasterSlider = NewObject<USlider>(this); MasterSlider->SetValue(G_BFSettings.MasterVolume); SettingsPanel->AddChild(MasterSlider);
	MakeText(SettingsPanel, TEXT("Soundeffekte"), 18.f);
	SfxSlider = NewObject<USlider>(this); SfxSlider->SetValue(G_BFSettings.SfxVolume); SettingsPanel->AddChild(SfxSlider);
	MakeText(SettingsPanel, TEXT("Musik"), 18.f);
	MusicSlider = NewObject<USlider>(this); MusicSlider->SetValue(G_BFSettings.MusicVolume); SettingsPanel->AddChild(MusicSlider);
	MakeText(SettingsPanel, TEXT("Kamera-Abstand"), 18.f);
	CamDistSlider = NewObject<USlider>(this); CamDistSlider->SetMinValue(200.f); CamDistSlider->SetMaxValue(1000.f); CamDistSlider->SetValue(G_BFSettings.CameraDistance); SettingsPanel->AddChild(CamDistSlider);
	MakeText(SettingsPanel, TEXT("Kamera-Höhe"), 18.f);
	CamHeightSlider = NewObject<USlider>(this); CamHeightSlider->SetMinValue(100.f); CamHeightSlider->SetMaxValue(500.f); CamHeightSlider->SetValue(G_BFSettings.CameraHeight); SettingsPanel->AddChild(CamHeightSlider);
	MakeText(SettingsPanel, TEXT("FOV"), 18.f);
	FovSlider = NewObject<USlider>(this); FovSlider->SetMinValue(60.f); FovSlider->SetMaxValue(120.f); FovSlider->SetValue(G_BFSettings.CameraFov); SettingsPanel->AddChild(FovSlider);
	MakeText(SettingsPanel, TEXT("Kamera-Winkel (+ = steiler, - = flacher)"), 18.f);
	CamAngleSlider = NewObject<USlider>(this); CamAngleSlider->SetMinValue(-15.f); CamAngleSlider->SetMaxValue(15.f); CamAngleSlider->SetValue(G_BFSettings.CameraAngle); SettingsPanel->AddChild(CamAngleSlider);
	MakeButton(SettingsPanel, TEXT("Tastenbelegung ändern (Tastatur)"), [this](){ ShowKeys(0); });
	MakeButton(SettingsPanel, TEXT("Arena: TAG"), [ToggleNight](){ ToggleNight(); }, 340.f, &NightLabelSettings);
	MakeButton(SettingsPanel, TEXT("Stummschalten umschalten"), [this](){ G_BFSettings.bMuted = !G_BFSettings.bMuted; G_BFSettings.Save(); SetStatus(G_BFSettings.bMuted ? TEXT("Stumm") : TEXT("Ton an")); });
	MakeButton(SettingsPanel, TEXT("Speichern und zurück"), [this]()
	{
		G_BFSettings.MasterVolume = MasterSlider->GetValue();
		G_BFSettings.SfxVolume = SfxSlider->GetValue();
		G_BFSettings.MusicVolume = MusicSlider->GetValue();
		G_BFSettings.CameraDistance = CamDistSlider->GetValue();
		G_BFSettings.CameraHeight = CamHeightSlider->GetValue();
		G_BFSettings.CameraFov = FovSlider->GetValue();
		G_BFSettings.CameraAngle = CamAngleSlider ? CamAngleSlider->GetValue() : 0.f;
		G_BFSettings.Save();
		if (auto* PC = PCOf(this)) { PC->CamDistance = G_BFSettings.CameraDistance; PC->CamHeight = G_BFSettings.CameraHeight; PC->CamFov = G_BFSettings.CameraFov; PC->CamAngle = G_BFSettings.CameraAngle; }
		ShowMain();
	});

	// --- Tastenbelegung (Tastatur) ---
	KeysPanel = MakePanel(TEXT("TASTENBELEGUNG (TASTATUR)"));
	MakeText(KeysPanel, TEXT("Aktion anklicken, dann neue Taste drücken (Esc bricht ab)."), 16.f);
	MakeText(KeysPanel, TEXT("Bereits belegte Taste: wird mit der anderen Aktion getauscht."), 16.f);
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
		UTextBlock* Label = nullptr;
		MakeButton(KeysPanel, FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *BFKeyDisplayName(BFKeyDefault(Action))),
			[this, i](){ BeginKeyCapture(i); }, 340.f, &Label);
		KeyCaptions.Add(Label);
	}
	MakeButton(KeysPanel, TEXT("Standard wiederherstellen"), [this]()
	{
		CancelKeyCapture();
		G_BFSettings.KeyBindings.ResetDefaults();
		G_BFSettings.Save();
		RefreshKeyLabels();
		RefreshControlsList();
		SetStatus(TEXT("Tastenbelegung zurückgesetzt"));
	});
	MakeButton(KeysPanel, TEXT("Zurück"), [this]()
	{
		CancelKeyCapture();
		if (KeysReturnTarget == 1) ShowPause(true);
		else if (KeysReturnTarget == 2) ShowControls();
		else ShowSettings();
	});

	// --- Lobby ---
	LobbyPanel = MakePanel(TEXT("LOBBY"));
	LobbyInfoText = MakeText(LobbyPanel, TEXT(""), 20.f);
	LobbyListBox = NewObject<UVerticalBox>(this);
	LobbyPanel->AddChild(LobbyListBox);
	ReadyButton = MakeButton(LobbyPanel, TEXT("Bereit"), [this](){ if (auto* PC = PCOf(this)) PC->RequestReady(); });
	SwitchTeamButton = MakeButton(LobbyPanel, TEXT("Team wechseln"), [this](){ if (auto* PC = PCOf(this)) PC->RequestSwitchTeam(); });
	StartMatchButton = MakeButton(LobbyPanel, TEXT("Match starten"), [this](){ if (auto* PC = PCOf(this)) PC->RequestStartMatch(); });
	for (int32 F : {1, 2, 3, 4})
	{
		const int32 Format = F;
		MakeButton(LobbyPanel, FString::Printf(TEXT("Format %dv%d"), Format, Format), [this, Format](){ if (auto* PC = PCOf(this)) PC->RequestSetFormat(Format); }, 200.f);
	}
	LeaveButton = MakeButton(LobbyPanel, TEXT("Verlassen"), [this](){ if (auto* PC = PCOf(this)) PC->LeaveToMenu(); });

	// --- Pause ---
	PausePanel = MakePanel(TEXT("PAUSE"));
	MakeButton(PausePanel, TEXT("Weiter"), [this](){ if (auto* PC = PCOf(this)) PC->TogglePause(); });
	MakeButton(PausePanel, TEXT("Tastenbelegung ändern (Tastatur)"), [this](){ ShowKeys(1); });
	MakeButton(PausePanel, TEXT("Dev-Modus: AUS"), [this](){ ToggleBFDevMode(); RefreshDevModeLabel(); }, 340.f, &DevModeLabel);
	MakeButton(PausePanel, TEXT("Arena: TAG"), [ToggleNight](){ ToggleNight(); }, 340.f, &NightLabelPause);
	MakeButton(PausePanel, TEXT("Zurück ins Menü"), [this](){ if (auto* PC = PCOf(this)) PC->LeaveToMenu(); });

	// --- Ergebnis ---
	ResultsPanel = MakePanel(TEXT("ERGEBNIS"));
	ResultsText = MakeText(ResultsPanel, TEXT(""), 24.f);
	MakeButton(ResultsPanel, TEXT("Revanche"), [this](){ if (auto* PC = PCOf(this)) PC->Rematch(); });
	MakeButton(ResultsPanel, TEXT("Zurück zur Lobby"), [this](){ if (auto* PC = PCOf(this)) PC->ReturnToLobby(); });
	MakeButton(ResultsPanel, TEXT("Hauptmenü"), [this](){ if (auto* PC = PCOf(this)) PC->LeaveToMenu(); });

	StatusText = MakeText(RootCanvas, TEXT(""), 18.f, FLinearColor(1.f, 0.9f, 0.4f));
	if (auto* CSlot = Cast<UCanvasPanelSlot>(StatusText->Slot)) { CSlot->SetAnchors(FAnchors(0.5f, 0.92f, 0.5f, 0.92f)); CSlot->SetAlignment(FVector2D(0.5f, 0.5f)); }

	RefreshNightLabels();
	RefreshKeyLabels();
	RefreshControlsList();
	ShowMain();
}

TSharedRef<SWidget> UBFMenuWidget::RebuildWidget()
{
	// Der Widget-Baum muss vor dem ersten Slate-Caching stehen (AddToViewport),
	// sonst wird ein leerer Spacer gecacht und NativeConstruct baut zu spaet.
	if (!bTreeBuilt) { BuildTree(); bTreeBuilt = true; }
	return Super::RebuildWidget();
}

void UBFMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

// Tastenaufnahme im Menue/Pausenmenue: nur waehrend CapturingKeyIndex >= 0.
// Rueckfallebene fuer fehlenden Widget-Fokus: ABFPlayerController::Tick.
bool UBFMenuWidget::HandleCapturedKey(const FKey& Pressed)
{
	if (CapturingKeyIndex < 0 || CapturingKeyIndex >= BFKeyActionCount) return false;
	if (Pressed == EKeys::Escape)
	{
		CancelKeyCapture();
		SetStatus(TEXT("Tastenbelegung: abgebrochen"));
		return true;
	}
	const EBFKeyAction Action = static_cast<EBFKeyAction>(CapturingKeyIndex);
	FString Message;
	if (BFSetKeyBinding(G_BFSettings.KeyBindings, Action, Pressed, &Message))
	{
		G_BFSettings.Save();
		CapturingKeyIndex = -1;
		RefreshKeyLabels();
		RefreshControlsList();
		SetStatus(Message);
		return true;
	}
	// Nicht zulaessige Taste: Aufnahme bleibt aktiv, Hinweis anzeigen.
	SetStatus(Message);
	return false;
}

FReply UBFMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsCapturingKey())
	{
		HandleCapturedKey(InKeyEvent.GetKey());
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UBFMenuWidget::BeginKeyCapture(int32 ActionIndex)
{
	if (ActionIndex < 0 || ActionIndex >= BFKeyActionCount) return;
	CapturingKeyIndex = ActionIndex;
	RefreshKeyLabels();
	SetStatus(TEXT("Neue Taste drücken (Esc = abbrechen)"));
	// Tasten-Fokus auf das Menue-Widget legen, damit NativeOnKeyDown die
	// naechste Taste erhaelt (auch Tab/Esc).
	SetKeyboardFocus();
}

void UBFMenuWidget::CancelKeyCapture()
{
	if (CapturingKeyIndex < 0) return;
	CapturingKeyIndex = -1;
	RefreshKeyLabels();
}

void UBFMenuWidget::RefreshKeyLabels()
{
	for (int32 i = 0; i < KeyCaptions.Num() && i < BFKeyActionCount; ++i)
	{
		if (!KeyCaptions[i]) continue;
		const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
		const FString KeyText = (CapturingKeyIndex == i)
			? FString(TEXT("Taste drücken …"))
			: BFKeyDisplayName(G_BFSettings.KeyBindings.Get(Action));
		KeyCaptions[i]->SetText(FText::FromString(FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *KeyText)));
	}
}

void UBFMenuWidget::RefreshControlsList()
{
	if (!ControlsKeyBox) return;
	ControlsKeyBox->ClearChildren();
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
		MakeText(ControlsKeyBox, FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *BFKeyDisplayName(G_BFSettings.KeyBindings.Get(Action))), 18.f);
	}
}

UButton* UBFMenuWidget::MakeButton(UPanelWidget* Parent, const FString& Label, TFunction<void()> Handler, float Width, UTextBlock** OutLabel)
{
	(void)Width;
	UButton* Btn = NewObject<UButton>(this);
	if (auto* Box = Cast<UVerticalBox>(Parent))
	{
		if (auto* VSlot = Cast<UVerticalBoxSlot>(Box->AddChild(Btn)))
			VSlot->SetHorizontalAlignment(HAlign_Center);
	}
	else if (Parent)
	{
		Parent->AddChild(Btn);
	}
	UTextBlock* T = NewObject<UTextBlock>(Btn);
	if (OutLabel) *OutLabel = T;
	T->SetText(FText::FromString(Label));
	T->SetFontSize(18);
	T->SetColorAndOpacity(FLinearColor(0.85f, 0.97f, 1.0f));
	Btn->AddChild(T);
	UBFButtonHandler* HandlerObj = NewObject<UBFButtonHandler>(this);
	HandlerObj->Callback = Handler;
	ButtonHandlers.Add(HandlerObj);
	Btn->OnClicked.AddUniqueDynamic(HandlerObj, &UBFButtonHandler::HandleClick);
	return Btn;
}

void UBFMenuWidget::RefreshDevModeLabel()
{
	if (DevModeLabel) DevModeLabel->SetText(FText::FromString(FString::Printf(TEXT("Dev-Modus: %s"), GetBFDevMode() ? TEXT("AN") : TEXT("AUS"))));
}

void UBFMenuWidget::RefreshNightLabels()
{
	const FText Label = FText::FromString(FString::Printf(TEXT("Arena: %s"), BFResolveNightMode() ? TEXT("NACHT") : TEXT("TAG")));
	if (NightLabelPause) NightLabelPause->SetText(Label);
	if (NightLabelSettings) NightLabelSettings->SetText(Label);
}

UTextBlock* UBFMenuWidget::MakeText(UPanelWidget* Parent, const FString& Label, float Size, FLinearColor Col)
{
	UTextBlock* T = NewObject<UTextBlock>(this);
	T->SetText(FText::FromString(Label));
	T->SetColorAndOpacity(Col);
	T->SetFontSize(static_cast<int32>(Size));
	if (auto* Box = Cast<UVerticalBox>(Parent))
	{
		if (auto* VSlot = Cast<UVerticalBoxSlot>(Box->AddChild(T))) VSlot->SetHorizontalAlignment(HAlign_Center);
	}
	else if (Parent) Parent->AddChild(T);
	return T;
}

UEditableTextBox* UBFMenuWidget::MakeEdit(UPanelWidget* Parent, const FString& Initial, float Width)
{
	UEditableTextBox* E = NewObject<UEditableTextBox>(this);
	E->SetText(FText::FromString(Initial));
	Parent->AddChild(E);
	return E;
}

UVerticalBox* UBFMenuWidget::PanelWithTitle(UWidget* Parent, const FString& Title)
{
	(void)Parent; (void)Title;
	return NewObject<UVerticalBox>(this);
}

void UBFMenuWidget::SetOnlyVisible(UWidget* Visible)
{
	// Panelwechsel beendet eine laufende Tastenaufnahme.
	if (Visible != KeysPanel) CancelKeyCapture();
	for (UWidget* W : {MainPanel, HostPanel, JoinPanel, BotsPanel, TrainingPanel, ControlsPanel, SettingsPanel, KeysPanel, LobbyPanel, PausePanel, ResultsPanel})
		if (W) W->SetVisibility(W == Visible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	for (int32 i = 0; i < PanelBoxes.Num() && i < PanelBackdrops.Num(); ++i)
		if (PanelBackdrops[i]) PanelBackdrops[i]->SetVisibility(PanelBoxes[i] == Visible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UBFMenuWidget::ShowMain() { SetOnlyVisible(MainPanel); }
void UBFMenuWidget::ShowHost() { SetOnlyVisible(HostPanel); }
void UBFMenuWidget::ShowJoin() { SetOnlyVisible(JoinPanel); }
void UBFMenuWidget::ShowBots() { SetOnlyVisible(BotsPanel); }
void UBFMenuWidget::ShowTraining() { SetOnlyVisible(TrainingPanel); }
void UBFMenuWidget::ShowControls() { RefreshControlsList(); SetOnlyVisible(ControlsPanel); }
void UBFMenuWidget::ShowSettings() { RefreshNightLabels(); SetOnlyVisible(SettingsPanel); }
void UBFMenuWidget::ShowKeys(int32 ReturnTarget)
{
	KeysReturnTarget = ReturnTarget;
	CapturingKeyIndex = -1;
	RefreshKeyLabels();
	SetOnlyVisible(KeysPanel);
	SetStatus(TEXT(""));
}
void UBFMenuWidget::ShowLobby() { SetOnlyVisible(LobbyPanel); RefreshLobby(); }
void UBFMenuWidget::ShowPause(bool bShow)
{
	if (bShow) RefreshDevModeLabel();
	if (bShow) RefreshNightLabels();
	if (bShow) SetOnlyVisible(PausePanel); else HideAll();
}
void UBFMenuWidget::ShowResults(bool bShow)
{
	if (!bShow) { HideAll(); return; }
	SetOnlyVisible(ResultsPanel);
	if (auto* PC = PCOf(this))
	{
		if (auto* GS = PC->GetWorld()->GetGameState<ABFGameState>())
		{
			ResultsText->SetText(FText::FromString(FString::Printf(TEXT("Blau %d : %d Orange\n%s"), GS->ScoreBlue, GS->ScoreOrange,
				GS->Winner == 0 ? TEXT("Blau gewinnt!") : GS->Winner == 1 ? TEXT("Orange gewinnt!") : TEXT("Unentschieden"))));
		}
	}
}
void UBFMenuWidget::HideAll()
{
	CancelKeyCapture();
	for (UWidget* W : {MainPanel, HostPanel, JoinPanel, BotsPanel, TrainingPanel, ControlsPanel, SettingsPanel, KeysPanel, LobbyPanel, PausePanel, ResultsPanel})
		if (W) W->SetVisibility(ESlateVisibility::Collapsed);
	for (UBorder* Frame : PanelBackdrops)
		if (Frame) Frame->SetVisibility(ESlateVisibility::Collapsed);
}
void UBFMenuWidget::SetStatus(const FString& Text) { if (StatusText) StatusText->SetText(FText::FromString(Text)); }
void UBFMenuWidget::SetMenuEnabled(bool bEnabled) { if (RootCanvas) RootCanvas->SetVisibility(bEnabled ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }

void UBFMenuWidget::RefreshLobby()
{
	if (!LobbyPanel || !LobbyPanel->IsVisible()) return;
	ABFPlayerController* PC = PCOf(this);
	ABFGameState* GS = PC ? PC->GetWorld()->GetGameState<ABFGameState>() : nullptr;
	if (!GS) return;
	LobbyInfoText->SetText(FText::FromString(FString::Printf(TEXT("%s  |  Format %dv%d  |  %d/%d Spieler"), *GS->SessionName, GS->Format, GS->Format, GS->LobbyPlayers.Num(), GS->Format * 2)));
	if (!LobbyListBox) return;
	LobbyListBox->ClearChildren();
	for (const auto& P : GS->LobbyPlayers)
	{
		UHorizontalBox* Row = NewObject<UHorizontalBox>(this);
		LobbyListBox->AddChild(Row);
		UTextBlock* T = NewObject<UTextBlock>(this);
		T->SetText(FText::FromString(FString::Printf(TEXT("%s  %s  %s  Ping %d ms"), *P.Name, P.Team == 0 ? TEXT("Blau") : TEXT("Orange"), P.bReady ? TEXT("Bereit") : TEXT("nicht bereit"), P.PingMs)));
		T->SetColorAndOpacity(P.bIsHost ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor::White);
		Row->AddChild(T);
		if (P.bIsHost) { UTextBlock* H = NewObject<UTextBlock>(this); H->SetText(FText::FromString(TEXT(" (Host)"))); Row->AddChild(H); }
		// Kick-Schaltflaeche fuer Host (nicht eigenes Fahrzeug)
		bool bLocalIsHost = false;
		if (PC && PC->PlayerState)
			if (auto* PS = Cast<ABFPlayerState>(PC->PlayerState)) bLocalIsHost = PS->bIsHost;
		if (PC && PC->IsLocalController() && bLocalIsHost && !P.bIsHost)
		{
			UButton* Kick = NewObject<UButton>(this);
			Row->AddChild(Kick);
			UTextBlock* KT = NewObject<UTextBlock>(Kick);
			KT->SetText(FText::FromString(TEXT("Kick")));
			Kick->AddChild(KT);
			const int32 SlotToKick = P.Slot;
			UBFButtonHandler* HandlerObj = NewObject<UBFButtonHandler>(this);
			HandlerObj->Callback = [this, PC, SlotToKick]() { KickTargetSlot = SlotToKick; PC->RequestKick(); };
			ButtonHandlers.Add(HandlerObj);
			Kick->OnClicked.AddUniqueDynamic(HandlerObj, &UBFButtonHandler::HandleClick);
		}
	}
	// Sichtbarkeit der Schaltflaechen
	bool bIsHost = false;
	if (PC && PC->PlayerState)
	{
		if (auto* PS = Cast<ABFPlayerState>(PC->PlayerState)) bIsHost = PS->bIsHost;
	}
	if (StartMatchButton) StartMatchButton->SetVisibility(bIsHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (ReadyButton) ReadyButton->SetVisibility(bIsHost ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (SwitchTeamButton) SwitchTeamButton->SetVisibility(bIsHost ? ESlateVisibility::Visible : ESlateVisibility::Visible);
	if (KickButton) KickButton->SetVisibility(ESlateVisibility::Collapsed);
}
