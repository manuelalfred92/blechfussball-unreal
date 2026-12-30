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
#include "Components/Image.h"
#include "Styling/SlateBrush.h"
#include "Engine/TextureRenderTarget2D.h"
#include "BFGaragePreview.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/Border.h"
#include "Blueprint/WidgetTree.h"
#include "BFPlayerState.h"
#include "BFSettings.h"
#include "BFProfile.h"
#include "BFCarCatalog.h"
#include "BFGraphics.h"
#include "BFUiStyle.h"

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
		// G5: abgerundete dunkle Platte mit feiner Cyan-Kante (BFUiStyle.h).
		Frame->SetBrush(BFUi::PanelBrush(14.f, 0.93f));
		Frame->SetPadding(FMargin(28.f, 24.f, 28.f, 24.f));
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
	// Issue #2: Zerstörung beim Waehlen des Modus (Bots/Hosten) umschaltbar.
	auto ToggleDemolition = [this]()
	{
		G_BFSettings.bDemolition = !G_BFSettings.bDemolition;
		G_BFSettings.Save();
		RefreshDemolitionLabels();
		SetStatus(FString::Printf(TEXT("Zerstörung: %s"), G_BFSettings.bDemolition ? TEXT("AN") : TEXT("AUS")));
	};

	// Ballwahl beim Modus; online gilt die Wahl des Hosts fuer alle.
	auto ToggleBall = [this]()
	{
		G_BFSettings.BallStyle = G_BFSettings.BallStyle == 0 ? 1 : 0;
		G_BFSettings.Save();
		RefreshBallLabels();
	};

	// --- Hauptmenue ---
	MainPanel = MakePanel(TEXT("HAUPTMENÜ"));
	NameEdit = MakeEdit(MainPanel, G_BFSettings.PlayerName);
	NameEdit->SetHintText(FText::FromString(TEXT("Spielername")));
	MakeButton(MainPanel, TEXT("Spiel hosten"), [this](){ ShowHost(); });
	MakeButton(MainPanel, TEXT("Spiel beitreten"), [this](){ ShowJoin(); });
	MakeButton(MainPanel, TEXT("Gegen Bots"), [this](){ ShowBots(); });
	MakeButton(MainPanel, TEXT("Training"), [this](){ ShowTraining(); });
	MakeButton(MainPanel, TEXT("Garage: Standard"), [this](){ ShowGarage(0); }, 340.f, &CarLabelMain);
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
	MakeButton(HostPanel, TEXT("Zerstörung: AN"), [ToggleDemolition](){ ToggleDemolition(); }, 340.f, &DemoLabelHost);
	MakeButton(HostPanel, TEXT("Ball: Blechball"), [ToggleBall](){ ToggleBall(); }, 340.f, &BallLabelHost);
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
	MakeButton(BotsPanel, TEXT("Zerstörung: AN"), [ToggleDemolition](){ ToggleDemolition(); }, 340.f, &DemoLabelBots);
	MakeButton(BotsPanel, TEXT("Ball: Blechball"), [ToggleBall](){ ToggleBall(); }, 340.f, &BallLabelBots);
	MakeButton(BotsPanel, TEXT("Match starten"), [this](){ if (auto* PC = PCOf(this)) PC->StartBotMatch(); });
	MakeButton(BotsPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Training ---
	TrainingPanel = MakePanel(TEXT("TRAINING"));
	MakeButton(TrainingPanel, TEXT("Freies Training"), [this](){ SelectedTraining = 0; if (auto* PC = PCOf(this)) PC->StartTraining(); });
	MakeButton(TrainingPanel, TEXT("Schusstraining"), [this](){ SelectedTraining = 1; if (auto* PC = PCOf(this)) PC->StartTraining(); });
	MakeButton(TrainingPanel, TEXT("Flankentraining"), [this](){ SelectedTraining = 2; if (auto* PC = PCOf(this)) PC->StartTraining(); });
	MakeButton(TrainingPanel, TEXT("Zerstörung: AN"), [ToggleDemolition](){ ToggleDemolition(); }, 340.f, &DemoLabelTraining);
	MakeButton(TrainingPanel, TEXT("Ball: Blechball"), [ToggleBall](){ ToggleBall(); }, 340.f, &BallLabelTraining);
	MakeButton(TrainingPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Steuerung ---
	// Beide Listen (Tastatur/Controller) werden aus der aktuellen Belegung
	// erzeugt (RefreshControlsList), damit sie nach Aenderungen stimmen.
	ControlsPanel = MakePanel(TEXT("STEUERUNG"));
	ControlsKeyBox = NewObject<UVerticalBox>(this);
	ControlsPanel->AddChild(ControlsKeyBox);
	MakeText(ControlsPanel, TEXT("Esc (Tastatur) / Start (Controller): Spielmenü (fest)"), 16.f);
	MakeText(ControlsPanel, TEXT("Rechter Stick (Controller): Kamera schwenken (fest)"), 16.f);
	MakeText(ControlsPanel, TEXT("Freeroll rollt in der Luft um die Längsachse."), 16.f);
	MakeButton(ControlsPanel, TEXT("Belegung Tastatur ändern"), [this](){ ShowKeyPanel(false, 2); });
	MakeButton(ControlsPanel, TEXT("Belegung Controller ändern"), [this](){ ShowKeyPanel(true, 2); });
	MakeButton(ControlsPanel, TEXT("Zurück"), [this](){ ShowMain(); });

	// --- Einstellungen ---
	SettingsPanel = MakePanel(TEXT("EINSTELLUNGEN"));
	MakeButton(SettingsPanel, TEXT("Kamera"), [this](){ ShowCameraSettings(); });
	MakeButton(SettingsPanel, TEXT("Grafik"), [this](){ ShowGraphicsSettings(); });
	MasterVolumeLabel = MakeText(SettingsPanel, TEXT("Hauptlautstärke"), 18.f);
	MasterSlider = NewObject<USlider>(this); MasterSlider->SetStepSize(0.01f); MasterSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); MasterSlider->SetValue(G_BFSettings.MasterVolume); SettingsPanel->AddChild(MasterSlider);
	SfxVolumeLabel = MakeText(SettingsPanel, TEXT("Soundeffekte"), 18.f);
	SfxSlider = NewObject<USlider>(this); SfxSlider->SetStepSize(0.01f); SfxSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); SfxSlider->SetValue(G_BFSettings.SfxVolume); SettingsPanel->AddChild(SfxSlider);
	MusicVolumeLabel = MakeText(SettingsPanel, TEXT("Musik"), 18.f);
	MusicSlider = NewObject<USlider>(this); MusicSlider->SetStepSize(0.01f); MusicSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); MusicSlider->SetValue(G_BFSettings.MusicVolume); SettingsPanel->AddChild(MusicSlider);
	NameTagLabel = MakeText(SettingsPanel, TEXT("Namensschild-Größe"), 18.f);
	NameTagSlider = NewObject<USlider>(this); NameTagSlider->SetMinValue(0.5f); NameTagSlider->SetMaxValue(3.f); NameTagSlider->SetStepSize(0.05f); NameTagSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); NameTagSlider->SetValue(BFClampNameTagScale(G_BFSettings.NameTagScale)); SettingsPanel->AddChild(NameTagSlider);
	MakeButton(SettingsPanel, TEXT("Tastenbelegung Tastatur ändern"), [this](){ ShowKeyPanel(false, 0); });
	MakeButton(SettingsPanel, TEXT("Tastenbelegung Controller ändern"), [this](){ ShowKeyPanel(true, 0); });
	MakeButton(SettingsPanel, TEXT("Arena: TAG"), [ToggleNight](){ ToggleNight(); }, 340.f, &NightLabelSettings);
	MakeButton(SettingsPanel, TEXT("Stummschalten umschalten"), [this](){ G_BFSettings.bMuted = !G_BFSettings.bMuted; G_BFSettings.Save(); SetStatus(G_BFSettings.bMuted ? TEXT("Stumm") : TEXT("Ton an")); });
	MakeButton(SettingsPanel, TEXT("Speichern und zurück"), [this]()
	{
		if (MasterSlider) G_BFSettings.MasterVolume = SnapSettingsSliderValue(MasterSlider, MasterSlider->GetValue());
		if (SfxSlider) G_BFSettings.SfxVolume = SnapSettingsSliderValue(SfxSlider, SfxSlider->GetValue());
		if (MusicSlider) G_BFSettings.MusicVolume = SnapSettingsSliderValue(MusicSlider, MusicSlider->GetValue());
		if (NameTagSlider) G_BFSettings.NameTagScale = BFClampNameTagScale(SnapSettingsSliderValue(NameTagSlider, NameTagSlider->GetValue()));
		G_BFSettings.Save();
		if (auto* PC = PCOf(this)) { PC->ApplyNameTagScale(); }
		if (SettingsReturnTarget == 1) ShowPause(true); else ShowMain();
	});

	// --- Einstellungen -> Kamera (P16) ---
	CameraPanel = MakePanel(TEXT("KAMERA"));
	CameraDistanceLabel = MakeText(CameraPanel, TEXT("Kamera-Abstand"), 18.f);
	CamDistSlider = NewObject<USlider>(this); CamDistSlider->SetMinValue(200.f); CamDistSlider->SetMaxValue(1000.f); CamDistSlider->SetStepSize(10.f); CamDistSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); CamDistSlider->SetValue(G_BFSettings.CameraDistance); CameraPanel->AddChild(CamDistSlider);
	CameraHeightLabel = MakeText(CameraPanel, TEXT("Kamera-Höhe"), 18.f);
	CamHeightSlider = NewObject<USlider>(this); CamHeightSlider->SetMinValue(100.f); CamHeightSlider->SetMaxValue(500.f); CamHeightSlider->SetStepSize(10.f); CamHeightSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); CamHeightSlider->SetValue(G_BFSettings.CameraHeight); CameraPanel->AddChild(CamHeightSlider);
	CameraFovLabel = MakeText(CameraPanel, TEXT("Sichtfeld (FOV)"), 18.f);
	FovSlider = NewObject<USlider>(this); FovSlider->SetMinValue(60.f); FovSlider->SetMaxValue(120.f); FovSlider->SetStepSize(1.f); FovSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); FovSlider->SetValue(G_BFSettings.CameraFov); CameraPanel->AddChild(FovSlider);
	CameraAngleLabel = MakeText(CameraPanel, TEXT("Kamera-Winkel (+ = steiler, - = flacher)"), 18.f);
	CamAngleSlider = NewObject<USlider>(this); CamAngleSlider->SetMinValue(-15.f); CamAngleSlider->SetMaxValue(15.f); CamAngleSlider->SetStepSize(0.5f); CamAngleSlider->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged); CamAngleSlider->SetValue(G_BFSettings.CameraAngle); CameraPanel->AddChild(CamAngleSlider);
	auto MakeCameraSlider = [&](const TCHAR* Label, float Min, float Max, float Step, float Value, UTextBlock*& OutLabel) -> USlider*
	{
		OutLabel = MakeText(CameraPanel, Label, 18.f);
		USlider* S = NewObject<USlider>(this);
		S->SetMinValue(Min); S->SetMaxValue(Max); S->SetStepSize(Step); S->SetValue(Value);
		S->OnValueChanged.AddDynamic(this, &UBFMenuWidget::HandleSettingsSliderChanged);
		CameraPanel->AddChild(S);
		return S;
	};
	UTextBlock* NewLabel = nullptr;
	CamStiffnessSlider = MakeCameraSlider(TEXT("Steifheit"), 0.f, 1.f, 0.05f, G_BFSettings.CameraStiffness, NewLabel); CameraStiffnessLabel = NewLabel;
	CamSwivelSlider = MakeCameraSlider(TEXT("Schwenkgeschwindigkeit"), 1.f, 10.f, 0.1f, G_BFSettings.CameraSwivelSpeed, NewLabel); CameraSwivelLabel = NewLabel;
	CamTransitionSlider = MakeCameraSlider(TEXT("Übergangsgeschwindigkeit"), 1.f, 2.f, 0.1f, G_BFSettings.CameraTransitionSpeed, NewLabel); CameraTransitionLabel = NewLabel;
	MakeButton(CameraPanel, TEXT("Kamerawackeln: AUS"), [this](){ bPendingCameraShake = !bPendingCameraShake; RefreshSettingsLabels(); }, 340.f, &CameraShakeLabel);
	// Setzt nur die Anzeige; gespeichert wird mit "Speichern und zurück".
	MakeButton(CameraPanel, TEXT("Kamera auf Standard"), [this]()
	{
		const FBFPhysicsProfileData& ProfileData = GetBFPhysicsProfileData();
		const BFSettingsData Defaults;
		CamDistSlider->SetValue(ProfileData.CameraDistance);
		CamHeightSlider->SetValue(ProfileData.CameraHeight);
		FovSlider->SetValue(ProfileData.CameraFov);
		CamAngleSlider->SetValue(0.f);
		CamStiffnessSlider->SetValue(Defaults.CameraStiffness);
		CamSwivelSlider->SetValue(Defaults.CameraSwivelSpeed);
		CamTransitionSlider->SetValue(Defaults.CameraTransitionSpeed);
		bPendingCameraShake = Defaults.bCameraShake;
		RefreshSettingsLabels();
	});
	MakeButton(CameraPanel, TEXT("Speichern und zurück"), [this]()
	{
		auto Read = [this](USlider* S) { return SnapSettingsSliderValue(S, S->GetValue()); };
		G_BFSettings.CameraDistance = Read(CamDistSlider);
		G_BFSettings.CameraHeight = Read(CamHeightSlider);
		G_BFSettings.CameraFov = Read(FovSlider);
		G_BFSettings.CameraAngle = Read(CamAngleSlider);
		G_BFSettings.CameraStiffness = Read(CamStiffnessSlider);
		G_BFSettings.CameraSwivelSpeed = Read(CamSwivelSlider);
		G_BFSettings.CameraTransitionSpeed = Read(CamTransitionSlider);
		G_BFSettings.bCameraShake = bPendingCameraShake;
		G_BFSettings.Save();
		if (auto* PC = PCOf(this)) { PC->CamDistance = G_BFSettings.CameraDistance; PC->CamHeight = G_BFSettings.CameraHeight; PC->CamFov = G_BFSettings.CameraFov; PC->CamAngle = G_BFSettings.CameraAngle; }
		// Nicht ShowSettings(): das wuerde noch nicht gespeicherte Lautstaerken verwerfen.
		SetOnlyVisible(SettingsPanel);
	});

	// --- Einstellungen -> Grafik (L2) ---
	GraphicsPanel = MakePanel(TEXT("GRAFIK"));
	MakeText(GraphicsPanel, TEXT("Auflösung: entspricht sie dem Bildschirm randlos, sonst Vollbild in der Größe."), 15.f);
	MakeButton(GraphicsPanel, TEXT("Auflösung: 1080p"), [this]()
	{
		PendingScreenRes = (BFGraphics::ClampStoredResolution(PendingScreenRes) + 1 + BFGraphics::ResolutionCount) % BFGraphics::ResolutionCount;
		RefreshGraphicsLabels();
	}, 340.f, &GraphicsResLabel);
	MakeButton(GraphicsPanel, TEXT("FPS-Limit: 120"), [this]()
	{
		PendingFpsLimit = BFGraphics::NextFpsLimit(PendingFpsLimit);
		RefreshGraphicsLabels();
	}, 340.f, &GraphicsFpsLabel);
	MakeButton(GraphicsPanel, TEXT("TSR: Qualität (100 %)"), [this]()
	{
		PendingTsrStage = (BFGraphics::ClampTsrStage(PendingTsrStage) + 1) % BFGraphics::TsrStageCount;
		RefreshGraphicsLabels();
	}, 340.f, &GraphicsTsrLabel);
	MakeButton(GraphicsPanel, TEXT("Detailstufe: Hoch"), [this]()
	{
		PendingDetail = (BFGraphics::ClampDetail(PendingDetail) + 1) % BFGraphics::DetailCount;
		RefreshGraphicsLabels();
	}, 340.f, &GraphicsDetailLabel);
	// L8: Raytracing nur anbieten, wenn die Hardware es kann (sonst ausgeblendet).
	if (BFGraphics::IsRayTracingSupported())
	{
		MakeButton(GraphicsPanel, TEXT("Raytracing: AUS"), [this]()
		{
			PendingRayTracing = BFGraphics::NextRayTracing(PendingRayTracing);
			RefreshGraphicsLabels();
		}, 340.f, &GraphicsRtLabel);
		MakeText(GraphicsPanel, TEXT("Raytracing: Niedrig = Hardware-Tracing, Mittel = Spiegelungen, Hoch = indirektes Licht und Spiegelungen."), 15.f);
	}
	MakeText(GraphicsPanel, TEXT("FPS-Limit ist eine Obergrenze. Detailstufe: Rasenhalme (Niedrig = aus, Mittel = weniger)."), 15.f);
	MakeButton(GraphicsPanel, TEXT("Speichern und zurück"), [this]()
	{
		G_BFSettings.ScreenRes = BFGraphics::ClampStoredResolution(PendingScreenRes);
		G_BFSettings.FpsLimit = BFGraphics::ClampFpsLimit(PendingFpsLimit);
		G_BFSettings.TsrStage = BFGraphics::ClampTsrStage(PendingTsrStage);
		G_BFSettings.DetailLevel = BFGraphics::ClampDetail(PendingDetail);
		G_BFSettings.RayTracing = BFGraphics::IsRayTracingSupported() ? BFGraphics::ClampRayTracing(PendingRayTracing) : 0;
		G_BFSettings.Save();
		BFGraphics::ApplySaved(GetWorld());
		SetOnlyVisible(SettingsPanel);
	});

	// --- Garage (Issue #4): grosse 3D-Vorschau des gewaehlten Autos ---
	GaragePanel = MakePanel(TEXT("GARAGE"));
	GarageNameLabel = MakeText(GaragePanel, TEXT("Auto"), 24.f, FLinearColor(1.f, 0.85f, 0.3f));
	GaragePreviewImage = NewObject<UImage>(this);
	if (auto* VSlot = Cast<UVerticalBoxSlot>(GaragePanel->AddChild(GaragePreviewImage)))
		VSlot->SetHorizontalAlignment(HAlign_Center);
	MakeButton(GaragePanel, TEXT("Vorheriges Auto"), [this](){ CycleGarageModel(-1); });
	MakeButton(GaragePanel, TEXT("Nächstes Auto"), [this](){ CycleGarageModel(1); });
	MakeButton(GaragePanel, TEXT("Drehen links"), [this](){ RotateGaragePreview(-30.f); });
	MakeButton(GaragePanel, TEXT("Drehen rechts"), [this](){ RotateGaragePreview(30.f); });
	MakeText(GaragePanel, TEXT("Pfeiltasten links/rechts drehen das Auto."), 16.f);
	MakeButton(GaragePanel, TEXT("Zurück"), [this](){ if (GarageReturnTarget == 1) ShowLobby(); else ShowMain(); });

	// --- Belegung Tastatur / Controller (Mehrfachbelegung, Freeroll) ---
	KeyPanelActions = { EBFKeyAction::Forward, EBFKeyAction::Backward, EBFKeyAction::SteerLeft, EBFKeyAction::SteerRight,
		EBFKeyAction::Jump, EBFKeyAction::Boost, EBFKeyAction::Drift, EBFKeyAction::FreeRollLeft, EBFKeyAction::FreeRollRight,
		EBFKeyAction::BallCam, EBFKeyAction::Scoreboard, EBFKeyAction::ResetBall, EBFKeyAction::ResetCar };
	PadPanelActions = { EBFKeyAction::PadThrottle, EBFKeyAction::PadBrake, EBFKeyAction::PadSteer, EBFKeyAction::PadPitch,
		EBFKeyAction::PadRoll, EBFKeyAction::PadJump, EBFKeyAction::PadBoost, EBFKeyAction::PadDrift, EBFKeyAction::PadBallCam,
		EBFKeyAction::FreeRollLeft, EBFKeyAction::FreeRollRight };
	auto BuildKeyPanel = [&](const FString& Title, bool bGamepad, const FString& Hint, const TArray<EBFKeyAction>& Actions, TArray<UTextBlock*>& Captions) -> UVerticalBox*
	{
		UVerticalBox* Panel = MakePanel(Title);
		MakeText(Panel, Hint, 16.f);
		MakeText(Panel, TEXT("Aktion anklicken, dann Eingabe: hinzufügen; dieselbe Eingabe erneut: entfernen."), 16.f);
		MakeText(Panel, TEXT("Bis zu 3 Belegungen je Aktion; gleiche Eingabe darf mehrere Aktionen auslösen."), 16.f);
		for (int32 i = 0; i < Actions.Num(); ++i)
		{
			UTextBlock* Label = nullptr;
			MakeButton(Panel, FString::Printf(TEXT("%s: –"), BFKeyActionLabel(Actions[i])),
				[this, bGamepad, i](){ BeginKeyCapture(bGamepad, i); }, 520.f, &Label);
			Captions.Add(Label);
		}
		MakeButton(Panel, TEXT("Standard wiederherstellen"), [this]()
		{
			CancelKeyCapture();
			G_BFSettings.KeyBindings.ResetDefaults();
			G_BFSettings.Save();
			RefreshKeyLabels();
			RefreshControlsList();
			SetStatus(TEXT("Belegung auf Standard zurückgesetzt"));
		});
		MakeButton(Panel, TEXT("Zurück"), [this](){ CancelKeyCapture(); ReturnFromKeyPanel(); });
		return Panel;
	};
	KeysPanel = BuildKeyPanel(TEXT("BELEGUNG TASTATUR"), false,
		TEXT("Taste oder Maustaste drücken (Esc bricht ab)."), KeyPanelActions, KeyCaptions);
	PadKeysPanel = BuildKeyPanel(TEXT("BELEGUNG CONTROLLER"), true,
		TEXT("Controller-Taste oder Stick/Trigger bewegen (Start bricht ab)."), PadPanelActions, PadKeyCaptions);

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
	MakeButton(LobbyPanel, TEXT("Garage: Standard"), [this](){ ShowGarage(1); }, 340.f, &CarLabelLobby);
	LeaveButton = MakeButton(LobbyPanel, TEXT("Verlassen"), [this](){ if (auto* PC = PCOf(this)) PC->LeaveToMenu(); });

	// --- Pause ---
	PausePanel = MakePanel(TEXT("PAUSE"));
	MakeButton(PausePanel, TEXT("Weiter"), [this](){ if (auto* PC = PCOf(this)) PC->TogglePause(); });
	MakeButton(PausePanel, TEXT("Einstellungen"), [this](){ ShowSettings(true); });
	MakeButton(PausePanel, TEXT("Tastenbelegung Tastatur ändern"), [this](){ ShowKeyPanel(false, 1); });
	MakeButton(PausePanel, TEXT("Tastenbelegung Controller ändern"), [this](){ ShowKeyPanel(true, 1); });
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
	RefreshDemolitionLabels();
	RefreshBallLabels();
	RefreshKeyLabels();
	RefreshControlsList();
	RefreshCarLabels();
	RefreshSettingsLabels();
	RefreshGraphicsLabels();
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

void UBFMenuWidget::NativeDestruct()
{
	CloseGaragePreview();
	if (IsValid(GaragePreviewActor)) GaragePreviewActor->Destroy();
	GaragePreviewActor = nullptr;
	Super::NativeDestruct();
}

// Belegungsaufnahme im Menue/Pausenmenue: nur waehrend CapturingKeyIndex >= 0.
// Rueckfallebene fuer fehlenden Widget-Fokus bzw. Achsen: ABFPlayerController::Tick.
bool UBFMenuWidget::HandleCapturedKey(const FKey& Pressed)
{
	if (CapturingKeyIndex < 0) return false;
	const TArray<EBFKeyAction>& Actions = (CapturingDevice == 1) ? PadPanelActions : KeyPanelActions;
	if (CapturingKeyIndex >= Actions.Num()) return false;
	const EBFKeyAction Action = Actions[CapturingKeyIndex];
	// Abbrechen mit den festen Pause-Tasten: Esc (Tastatur), Start (Controller).
	if (Pressed == EKeys::Escape || Pressed == EKeys::Gamepad_Special_Right)
	{
		CancelKeyCapture();
		SetStatus(TEXT("Belegung: abgebrochen"));
		return true;
	}
	// Das Panel bestimmt das Geraet: Tastatur-Panel nur Tastaturtasten,
	// Controller-Panel nur Gamepad-Tasten/Achsen (auch bei Freeroll).
	if (CapturingDevice == 1 && !Pressed.IsGamepadKey()) return false;
	if (CapturingDevice == 0 && Pressed.IsGamepadKey()) return false;
	FString Message;
	const EBFBindingEditResult Result = BFToggleKeyBinding(G_BFSettings.KeyBindings, Action, Pressed, &Message);
	if (Result == EBFBindingEditResult::InvalidKey)
	{
		// Nicht zulaessige Eingabe: Aufnahme bleibt aktiv, Hinweis anzeigen.
		SetStatus(Message);
		return false;
	}
	G_BFSettings.Save();
	CapturingKeyIndex = -1;
	RefreshKeyLabels();
	RefreshControlsList();
	SetStatus(Message);
	return true;
}

FReply UBFMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsCapturingKey())
	{
		HandleCapturedKey(InKeyEvent.GetKey());
		return FReply::Handled();
	}
	if (GaragePanel && GaragePanel->IsVisible())
	{
		const FKey Key = InKeyEvent.GetKey();
		if (Key == EKeys::Left) { RotateGaragePreview(-30.f); return FReply::Handled(); }
		if (Key == EKeys::Right) { RotateGaragePreview(30.f); return FReply::Handled(); }
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

// Issue #1: Maustasten erreichen UMG als Vorschau-Mausereignis (Tunnel), bevor
// der Button unter dem Zeiger klickt. Waehrend der Tastaturaufnahme wird der
// Klick als Belegung verbraucht; im Controller-Panel bleibt er ohne Wirkung.
FReply UBFMenuWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsCapturingKey() && GetCapturingDevice() == 0)
	{
		const FKey Button = InMouseEvent.GetEffectingButton();
		if (BFIsMouseButtonKey(Button))
		{
			HandleCapturedKey(Button);
			return FReply::Handled();
		}
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

void UBFMenuWidget::BeginKeyCapture(bool bGamepad, int32 ActionIndex)
{
	const TArray<EBFKeyAction>& Actions = bGamepad ? PadPanelActions : KeyPanelActions;
	if (ActionIndex < 0 || ActionIndex >= Actions.Num()) return;
	CapturingDevice = bGamepad ? 1 : 0;
	CapturingKeyIndex = ActionIndex;
	RefreshKeyLabels();
	SetStatus(bGamepad ? TEXT("Controller-Eingabe drücken (Start = abbrechen)") : TEXT("Neue Taste oder Maustaste drücken (Esc = abbrechen)"));
	// Tasten-Fokus auf das Menue-Widget legen, damit NativeOnKeyDown die
	// naechste Taste/Button-Eingabe erhaelt (auch Tab/Esc/Gamepad-Buttons).
	SetKeyboardFocus();
}

void UBFMenuWidget::CancelKeyCapture()
{
	if (CapturingKeyIndex < 0) return;
	CapturingKeyIndex = -1;
	RefreshKeyLabels();
}

void UBFMenuWidget::ReturnFromKeyPanel()
{
	if (KeysReturnTarget == 1) ShowPause(true);
	else if (KeysReturnTarget == 2) ShowControls();
	// SettingsReturnTarget unveraendert uebergeben: aus der Pause geoeffnete
	// Einstellungen fuehren nach "Speichern und zurueck" weiter in die Pause.
	else ShowSettings(SettingsReturnTarget == 1);
}

void UBFMenuWidget::RefreshKeyLabels()
{
	auto RefreshPanel = [this](const TArray<EBFKeyAction>& Actions, const TArray<UTextBlock*>& Captions, bool bGamepad)
	{
		for (int32 i = 0; i < Captions.Num() && i < Actions.Num(); ++i)
		{
			if (!Captions[i]) continue;
			const EBFKeyAction Action = Actions[i];
			FString KeyText;
			if (CapturingKeyIndex == i && CapturingDevice == (bGamepad ? 1 : 0))
			{
				KeyText = bGamepad ? TEXT("Eingabe …") : TEXT("Taste drücken …");
			}
			else
			{
				for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
				{
					const FKey K = G_BFSettings.KeyBindings.Get(Action, s);
					if (!K.IsValid() || K.IsGamepadKey() != bGamepad) continue;
					if (!KeyText.IsEmpty()) KeyText += TEXT(", ");
					KeyText += BFKeyDisplayName(K);
				}
				if (KeyText.IsEmpty()) KeyText = TEXT("–");
			}
			Captions[i]->SetText(FText::FromString(FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *KeyText)));
		}
	};
	RefreshPanel(KeyPanelActions, KeyCaptions, false);
	RefreshPanel(PadPanelActions, PadKeyCaptions, true);
}

void UBFMenuWidget::RefreshControlsList()
{
	if (!ControlsKeyBox) return;
	ControlsKeyBox->ClearChildren();
	auto AddSection = [this](const FString& Title, const TArray<EBFKeyAction>& Actions, bool bGamepad)
	{
		MakeText(ControlsKeyBox, Title, 18.f, FLinearColor(1.f, 0.85f, 0.3f));
		for (const EBFKeyAction Action : Actions)
		{
			FString KeyText;
			for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
			{
				const FKey K = G_BFSettings.KeyBindings.Get(Action, s);
				if (!K.IsValid() || K.IsGamepadKey() != bGamepad) continue;
				if (!KeyText.IsEmpty()) KeyText += TEXT(", ");
				KeyText += BFKeyDisplayName(K);
			}
			if (KeyText.IsEmpty()) KeyText = TEXT("–");
			MakeText(ControlsKeyBox, FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *KeyText), 16.f);
		}
	};
	AddSection(TEXT("Tastatur"), KeyPanelActions, false);
	AddSection(TEXT("Controller"), PadPanelActions, true);
}

UButton* UBFMenuWidget::MakeButton(UPanelWidget* Parent, const FString& Label, TFunction<void()> Handler, float Width, UTextBlock** OutLabel)
{
	(void)Width;
	UButton* Btn = NewObject<UButton>(this);
	// G5: einheitliche dunkelblaue Schaltflaeche (Hover heller, Druck bernstein).
	Btn->SetStyle(BFUi::ButtonStyle());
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
	T->SetColorAndOpacity(BFUi::TextLight());
	BFUi::Shadow(T, 0.45f, 1.f);
	Btn->AddChild(T);
	UBFButtonHandler* HandlerObj = NewObject<UBFButtonHandler>(this);
	HandlerObj->Callback = Handler;
	ButtonHandlers.Add(HandlerObj);
	Btn->OnClicked.AddUniqueDynamic(HandlerObj, &UBFButtonHandler::HandleClick);
	return Btn;
}

void UBFMenuWidget::RefreshCarLabels()
{
	const FText Label = FText::FromString(FString::Printf(TEXT("Garage: %s"), *BFCarModelTitle(G_BFSettings.CarModel)));
	if (CarLabelMain) CarLabelMain->SetText(Label);
	if (CarLabelLobby) CarLabelLobby->SetText(Label);
}

void UBFMenuWidget::RefreshGarageLabels()
{
	if (GarageNameLabel)
	{
		const int32 Index = BFClampCarModel(G_BFSettings.CarModel);
		GarageNameLabel->SetText(FText::FromString(FString::Printf(TEXT("%s  (%d/%d)"), *BFCarModelTitle(Index), Index + 1, BFCarModelCount)));
	}
}

void UBFMenuWidget::CycleGarageModel(int32 Delta)
{
	// Issue #4: Auswahl in der Garage, Vorschau und Labels sofort mitziehen.
	G_BFSettings.CarModel = ((BFClampCarModel(G_BFSettings.CarModel) + Delta) % BFCarModelCount + BFCarModelCount) % BFCarModelCount;
	G_BFSettings.Save();
	RefreshCarLabels();
	RefreshGarageLabels();
	if (GaragePreviewActor) GaragePreviewActor->SetPreviewModel(G_BFSettings.CarModel);
	if (auto* PC = PCOf(this))
	{
		if (PC->GetNetMode() == NM_Client) PC->Server_SetCarModel(G_BFSettings.CarModel);
	}
}

void UBFMenuWidget::RotateGaragePreview(float DeltaDeg)
{
	if (GaragePreviewActor) GaragePreviewActor->RotateBy(DeltaDeg);
}

void UBFMenuWidget::CloseGaragePreview()
{
	if (IsValid(GaragePreviewActor)) GaragePreviewActor->SetPreviewActive(false);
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

void UBFMenuWidget::RefreshBallLabels()
{
	const FText Label = FText::FromString(G_BFSettings.BallStyle == 1 ? TEXT("Ball: Leder") : TEXT("Ball: Blechball"));
	if (BallLabelBots) BallLabelBots->SetText(Label);
	if (BallLabelHost) BallLabelHost->SetText(Label);
	if (BallLabelTraining) BallLabelTraining->SetText(Label);
}

void UBFMenuWidget::RefreshDemolitionLabels()
{
	// Issue #2: Zerstörung im Modus (Bots/Hosten) umschaltbar.
	const FText Label = FText::FromString(FString::Printf(TEXT("Zerstörung: %s"), G_BFSettings.bDemolition ? TEXT("AN") : TEXT("AUS")));
	if (DemoLabelBots) DemoLabelBots->SetText(Label);
	if (DemoLabelHost) DemoLabelHost->SetText(Label);
	if (DemoLabelTraining) DemoLabelTraining->SetText(Label);
}

float UBFMenuWidget::SnapSettingsSliderValue(USlider* Slider, float Value) const
{
	if (!Slider) return Value;
	// SetStepSize rastet beim Ziehen mit der Maus nicht ein, darum wird
	// beim Auslesen gerundet; RefreshSettingsLabels und das Speichern
	// verwenden beide diese Funktion.
	float Step = 0.f;
	if (Slider == CamDistSlider || Slider == CamHeightSlider) Step = 10.f;
	else if (Slider == FovSlider) Step = 1.f;
	else if (Slider == CamAngleSlider) Step = 0.5f;
	else if (Slider == MasterSlider || Slider == SfxSlider || Slider == MusicSlider) Step = 0.01f;
	else if (Slider == NameTagSlider || Slider == CamStiffnessSlider) Step = 0.05f;
	else if (Slider == CamSwivelSlider || Slider == CamTransitionSlider) Step = 0.1f;
	const float Snapped = Step > 0.f ? FMath::GridSnap(Value, Step) : Value;
	return FMath::Clamp(Snapped, Slider->GetMinValue(), Slider->GetMaxValue());
}

void UBFMenuWidget::HandleSettingsSliderChanged(float Value)
{
	// P15c: Regler rastet auch beim Mausziehen auf dem festen Schritt ein.
	// Der Handler setzt den Regler mit genau diesem Wert auf das gerundete
	// Vielfache; SetValue loest den Delegate erneut aus (dafuer der Schutz).
	if (!bSnappingSettingsSlider)
	{
		bSnappingSettingsSlider = true;
		for (UVerticalBox* Panel : {SettingsPanel, CameraPanel})
		{
			for (int32 i = 0; Panel && i < Panel->GetChildrenCount(); ++i)
			{
				USlider* S = Cast<USlider>(Panel->GetChildAt(i));
				if (!S || !FMath::IsNearlyEqual(S->GetValue(), Value, 1e-4f)) continue;
				const float Snapped = SnapSettingsSliderValue(S, Value);
				if (FMath::Abs(Snapped - Value) > 1e-5f) S->SetValue(Snapped);
			}
		}
		bSnappingSettingsSlider = false;
	}
	// Anzeige immer aus den (gerundeten) Reglerwerten neu aufbauen.
	RefreshSettingsLabels();
}

void UBFMenuWidget::RefreshSettingsLabels()
{
	// Waechrend BuildTree koennen einzelne Regler/Beschriftungen noch
	// fehlen (SetValue loest den Delegate bereits aus) - je Zeile pruefen.
	if (MasterVolumeLabel && MasterSlider)
		MasterVolumeLabel->SetText(FText::FromString(FString::Printf(TEXT("Hauptlautstärke: %d %%"), FMath::RoundToInt(SnapSettingsSliderValue(MasterSlider, MasterSlider->GetValue()) * 100.f))));
	if (SfxVolumeLabel && SfxSlider)
		SfxVolumeLabel->SetText(FText::FromString(FString::Printf(TEXT("Soundeffekte: %d %%"), FMath::RoundToInt(SnapSettingsSliderValue(SfxSlider, SfxSlider->GetValue()) * 100.f))));
	if (MusicVolumeLabel && MusicSlider)
		MusicVolumeLabel->SetText(FText::FromString(FString::Printf(TEXT("Musik: %d %%"), FMath::RoundToInt(SnapSettingsSliderValue(MusicSlider, MusicSlider->GetValue()) * 100.f))));
	if (CameraDistanceLabel && CamDistSlider)
		CameraDistanceLabel->SetText(FText::FromString(FString::Printf(TEXT("Kamera-Abstand: %d"), FMath::RoundToInt(SnapSettingsSliderValue(CamDistSlider, CamDistSlider->GetValue())))));
	if (CameraHeightLabel && CamHeightSlider)
		CameraHeightLabel->SetText(FText::FromString(FString::Printf(TEXT("Kamera-Höhe: %d"), FMath::RoundToInt(SnapSettingsSliderValue(CamHeightSlider, CamHeightSlider->GetValue())))));
	if (CameraFovLabel && FovSlider)
		CameraFovLabel->SetText(FText::FromString(FString::Printf(TEXT("Sichtfeld (FOV): %d°"), FMath::RoundToInt(SnapSettingsSliderValue(FovSlider, FovSlider->GetValue())))));
	if (CameraAngleLabel && CamAngleSlider)
	{
		FString AngleText = FString::Printf(TEXT("%.1f"), SnapSettingsSliderValue(CamAngleSlider, CamAngleSlider->GetValue()));
		AngleText.ReplaceInline(TEXT("."), TEXT(","));
		CameraAngleLabel->SetText(FText::FromString(FString::Printf(TEXT("Kamera-Winkel: %s° (+ = steiler, - = flacher)"), *AngleText)));
	}
	auto SetDecimal = [this](UTextBlock* Label, USlider* Slider, const TCHAR* Name, int32 Digits, const TCHAR* Hint)
	{
		if (!Label || !Slider) return;
		FString Text = FString::Printf(TEXT("%.*f"), Digits, SnapSettingsSliderValue(Slider, Slider->GetValue()));
		Text.ReplaceInline(TEXT("."), TEXT(","));
		Label->SetText(FText::FromString(FString::Printf(TEXT("%s: %s%s"), Name, *Text, Hint)));
	};
	SetDecimal(CameraStiffnessLabel, CamStiffnessSlider, TEXT("Steifheit"), 2, TEXT(" (niedriger = bei Tempo weiter weg)"));
	SetDecimal(CameraSwivelLabel, CamSwivelSlider, TEXT("Schwenkgeschwindigkeit"), 1, TEXT(" (rechter Stick)"));
	SetDecimal(CameraTransitionLabel, CamTransitionSlider, TEXT("Übergangsgeschwindigkeit"), 1, TEXT(" (Ball-/Autokamera)"));
	if (CameraShakeLabel) CameraShakeLabel->SetText(FText::FromString(bPendingCameraShake ? TEXT("Kamerawackeln: AN") : TEXT("Kamerawackeln: AUS")));
	if (NameTagLabel && NameTagSlider)
	{
		FString TagText = FString::Printf(TEXT("%.2f"), SnapSettingsSliderValue(NameTagSlider, NameTagSlider->GetValue()));
		TagText.ReplaceInline(TEXT("."), TEXT(","));
		NameTagLabel->SetText(FText::FromString(FString::Printf(TEXT("Namensschild-Größe: %s"), *TagText)));
	}
}

UTextBlock* UBFMenuWidget::MakeText(UPanelWidget* Parent, const FString& Label, float Size, FLinearColor Col)
{
	UTextBlock* T = NewObject<UTextBlock>(this);
	T->SetText(FText::FromString(Label));
	T->SetColorAndOpacity(Col);
	T->SetFontSize(static_cast<int32>(Size));
	// G5: dunkler Schatten, damit helle Schrift auch ueber hellem Stadion liest.
	BFUi::Shadow(T, 0.70f);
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
	// Panelwechsel beendet eine laufende Belegungsaufnahme.
	if (Visible != KeysPanel && Visible != PadKeysPanel) CancelKeyCapture();
	// Issue #4: Vorschau nur waehrend die Garage sichtbar ist rendern.
	if (Visible != GaragePanel) CloseGaragePreview();
	for (UWidget* W : {MainPanel, HostPanel, JoinPanel, BotsPanel, TrainingPanel, ControlsPanel, SettingsPanel, CameraPanel, GraphicsPanel, GaragePanel, KeysPanel, PadKeysPanel, LobbyPanel, PausePanel, ResultsPanel})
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
void UBFMenuWidget::ShowSettings(bool bFromPause)
{
	SettingsReturnTarget = bFromPause ? 1 : 0;
	// Beim Oeffnen alle Regler aus den gespeicherten Einstellungen neu laden
	// (gerundet auf die festen Schritte) und die Beschriftungen aktualisieren.
	// SetValue loest dabei HandleSettingsSliderChanged aus; der anschliessende
	// explizite Refresh deckt auch noch nicht gebundene Regler ab.
	if (MasterSlider) MasterSlider->SetValue(SnapSettingsSliderValue(MasterSlider, G_BFSettings.MasterVolume));
	if (SfxSlider) SfxSlider->SetValue(SnapSettingsSliderValue(SfxSlider, G_BFSettings.SfxVolume));
	if (MusicSlider) MusicSlider->SetValue(SnapSettingsSliderValue(MusicSlider, G_BFSettings.MusicVolume));
	if (NameTagSlider) NameTagSlider->SetValue(SnapSettingsSliderValue(NameTagSlider, BFClampNameTagScale(G_BFSettings.NameTagScale)));
	RefreshNightLabels();
	RefreshSettingsLabels();
	SetOnlyVisible(SettingsPanel);
}
void UBFMenuWidget::ShowCameraSettings()
{
	auto Set = [this](USlider* S, float Value) { if (S) S->SetValue(SnapSettingsSliderValue(S, Value)); };
	Set(CamDistSlider, G_BFSettings.CameraDistance);
	Set(CamHeightSlider, G_BFSettings.CameraHeight);
	Set(FovSlider, G_BFSettings.CameraFov);
	Set(CamAngleSlider, G_BFSettings.CameraAngle);
	Set(CamStiffnessSlider, G_BFSettings.CameraStiffness);
	Set(CamSwivelSlider, G_BFSettings.CameraSwivelSpeed);
	Set(CamTransitionSlider, G_BFSettings.CameraTransitionSpeed);
	bPendingCameraShake = G_BFSettings.bCameraShake;
	RefreshSettingsLabels();
	SetOnlyVisible(CameraPanel);
}
void UBFMenuWidget::ShowGraphicsSettings()
{
	// L2: gespeicherte Auswahl laden; "Speichern und zurück" schreibt und wendet an.
	PendingScreenRes = BFGraphics::ResolveResolution(G_BFSettings.ScreenRes);
	PendingFpsLimit = BFGraphics::ClampFpsLimit(G_BFSettings.FpsLimit);
	PendingTsrStage = BFGraphics::ClampTsrStage(G_BFSettings.TsrStage);
	PendingDetail = BFGraphics::ClampDetail(G_BFSettings.DetailLevel);
	PendingRayTracing = BFGraphics::IsRayTracingSupported() ? BFGraphics::ClampRayTracing(G_BFSettings.RayTracing) : 0;
	RefreshGraphicsLabels();
	SetOnlyVisible(GraphicsPanel);
}
void UBFMenuWidget::RefreshGraphicsLabels()
{
	if (GraphicsResLabel)
		GraphicsResLabel->SetText(FText::FromString(FString::Printf(TEXT("Auflösung: %s"), *BFGraphics::ResolutionLabel(BFGraphics::ClampStoredResolution(PendingScreenRes)))));
	if (GraphicsFpsLabel)
		GraphicsFpsLabel->SetText(FText::FromString(FString::Printf(TEXT("FPS-Limit: %d"), BFGraphics::ClampFpsLimit(PendingFpsLimit))));
	if (GraphicsTsrLabel)
		GraphicsTsrLabel->SetText(FText::FromString(FString::Printf(TEXT("TSR: %s"), *BFGraphics::TsrLabel(BFGraphics::ClampTsrStage(PendingTsrStage)))));
	if (GraphicsDetailLabel)
		GraphicsDetailLabel->SetText(FText::FromString(FString::Printf(TEXT("Detailstufe: %s"), *BFGraphics::DetailLabel(BFGraphics::ClampDetail(PendingDetail)))));
	if (GraphicsRtLabel)
		GraphicsRtLabel->SetText(FText::FromString(FString::Printf(TEXT("Raytracing: %s"), *BFGraphics::RayTracingLabel(BFGraphics::ClampRayTracing(PendingRayTracing)))));
}
void UBFMenuWidget::ShowKeyPanel(bool bGamepad, int32 ReturnTarget)
{
	KeysReturnTarget = ReturnTarget;
	CapturingKeyIndex = -1;
	RefreshKeyLabels();
	SetOnlyVisible(bGamepad ? PadKeysPanel : KeysPanel);
	SetStatus(TEXT(""));
}
void UBFMenuWidget::ShowGarage(int32 ReturnTarget)
{
	// Issue #4: eigene Garage-Seite mit grosser 3D-Vorschau des gewaehlten Autos.
	GarageReturnTarget = ReturnTarget;
	if (GetWorld() && !IsValid(GaragePreviewActor))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GaragePreviewActor = GetWorld()->SpawnActor<ABFGaragePreview>(ABFGaragePreview::StaticClass(),
			FVector(0.f, 0.f, -30000.f), FRotator::ZeroRotator, Params);
	}
	if (IsValid(GaragePreviewActor))
	{
		GaragePreviewActor->SetPreviewModel(G_BFSettings.CarModel);
		GaragePreviewActor->SetPreviewActive(true);
		if (GaragePreviewImage)
		{
			if (UTextureRenderTarget2D* RT = GaragePreviewActor->GetRenderTarget())
			{
				FSlateBrush Brush;
				Brush.SetResourceObject(RT);
				Brush.ImageSize = FVector2D(520.f, 325.f);
				Brush.DrawAs = ESlateBrushDrawType::Image;
				GaragePreviewImage->SetBrush(Brush);
			}
		}
	}
	RefreshGarageLabels();
	SetOnlyVisible(GaragePanel);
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
	CloseGaragePreview();
	for (UWidget* W : {MainPanel, HostPanel, JoinPanel, BotsPanel, TrainingPanel, ControlsPanel, SettingsPanel, CameraPanel, GraphicsPanel, GaragePanel, KeysPanel, PadKeysPanel, LobbyPanel, PausePanel, ResultsPanel})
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
