#include "BFBFHudWidget.h"
#include "BFGameState.h"
#include "BFPlayerController.h"
#include "Engine/World.h"
#include "BFAudio.h"
#include "BFCarActor.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Blueprint/WidgetTree.h"

static void SetT(UTextBlock* T, const FString& S) { if (T) T->SetText(FText::FromString(S)); }
static ABFPlayerController* OwningPC(const UUserWidget* W)
{
	if (!W) return nullptr;
	if (ABFPlayerController* PC = Cast<ABFPlayerController>(W->GetOwningPlayer())) return PC;
	if (UWorld* World = W->GetWorld()) return Cast<ABFPlayerController>(World->GetFirstPlayerController());
	return nullptr;
}

void UBFBFHudWidget::BuildTree()
{
	// RebuildWidget kann vor Initialize() laufen (WidgetTree noch null).
	if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	RootCanvas = NewObject<UCanvasPanel>(this);
	WidgetTree->RootWidget = RootCanvas;
	// Pixel-Offsets statt Bruchteile: bei 0.085*1440=122px lag "Time" unter
	// dem Panel (bis 118px). Jetzt alle drei Zeilen garantiert im Panel.
	auto TopCenter = [&](UTextBlock* T, float TopPx, float HeightPx, float Size) {
		RootCanvas->AddChild(T);
		if (auto* CSlot = Cast<UCanvasPanelSlot>(T->Slot))
		{
			CSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
			CSlot->SetAlignment(FVector2D(0.5f, 0.0f));
			CSlot->SetOffsets(FMargin(-210.f, TopPx, 210.f, TopPx + HeightPx));
		}
		T->SetFontSize(static_cast<int32>(Size));
	};
	// Dunkelblaue Panels (UBorder) hinter Score/Zeit, Boost und Speed/Info.
	auto PanelRect = [&](FAnchors Anch, FMargin Offs, FVector2D Align) {
		UBorder* P = NewObject<UBorder>(this);
		P->SetBrushColor(FLinearColor(0.02f, 0.05f, 0.12f, 0.78f));
		RootCanvas->AddChild(P);
		if (auto* S = Cast<UCanvasPanelSlot>(P->Slot)) { S->SetAnchors(Anch); S->SetOffsets(Offs); S->SetAlignment(Align); }
	};
	PanelRect(FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FMargin(-210.f, 8.f, 210.f, 118.f), FVector2D(0.5f, 0.0f));
	TitleText = NewObject<UTextBlock>(this);
	SetT(TitleText, TEXT("BLECHFUSSBALL"));
	TitleText->SetColorAndOpacity(FLinearColor(0.35f, 0.9f, 1.0f));
	TopCenter(TitleText, 12.f, 22.f, 14.f);
	ScoreText = NewObject<UTextBlock>(this);
	SetT(ScoreText, TEXT("Blau 0 : 0 Orange"));
	ScoreText->SetColorAndOpacity(FLinearColor(1, 0.9, 0.3));
	TopCenter(ScoreText, 38.f, 40.f, 30.f);
	TimeText = NewObject<UTextBlock>(this);
	SetT(TimeText, TEXT("05:00"));
	TopCenter(TimeText, 82.f, 32.f, 24.f);
	BannerText = NewObject<UTextBlock>(this);
	SetT(BannerText, TEXT(""));
	BannerText->SetColorAndOpacity(FLinearColor(1, 1, 1));
	RootCanvas->AddChild(BannerText);
	if (auto* CSlot = Cast<UCanvasPanelSlot>(BannerText->Slot))
	{
		CSlot->SetAnchors(FAnchors(0.5f, 0.35f, 0.5f, 0.35f));
		CSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	}
	BannerText->SetFontSize(56);
	PanelRect(FAnchors(1.0f, 1.0f, 1.0f, 1.0f), FMargin(-330.f, -135.f, -18.f, -18.f), FVector2D(1.0f, 1.0f));
	PanelRect(FAnchors(0.0f, 1.0f, 0.0f, 1.0f), FMargin(18.f, -135.f, 330.f, -18.f), FVector2D(0.0f, 1.0f));
	InfoText = NewObject<UTextBlock>(this);
	SetT(InfoText, TEXT(""));
	InfoText->SetFontSize(16);
	InfoText->SetColorAndOpacity(FLinearColor(0.8f, 0.9f, 1.0f));
	RootCanvas->AddChild(InfoText);
	if (auto* CSlot = Cast<UCanvasPanelSlot>(InfoText->Slot)) { CSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f)); CSlot->SetAlignment(FVector2D(0.0f, 1.0f)); CSlot->SetOffsets(FMargin(30.f, -112.f, 312.f, -92.f)); }
	SpeedText = NewObject<UTextBlock>(this);
	SetT(SpeedText, TEXT("0 km/h"));
	SpeedText->SetFontSize(20);
	SpeedText->SetColorAndOpacity(FLinearColor(1.0f, 0.9f, 0.4f));
	RootCanvas->AddChild(SpeedText);
	if (auto* CSlot = Cast<UCanvasPanelSlot>(SpeedText->Slot)) { CSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f)); CSlot->SetAlignment(FVector2D(0.0f, 1.0f)); CSlot->SetOffsets(FMargin(30.f, -80.f, 312.f, -48.f)); }
	// Boost gross rechts unten
	BoostText = NewObject<UTextBlock>(this);
	SetT(BoostText, TEXT("Boost 33"));
	BoostText->SetFontSize(28);
	BoostText->SetColorAndOpacity(FLinearColor(0.35f, 0.95f, 1.0f));
	RootCanvas->AddChild(BoostText);
	if (auto* CSlot = Cast<UCanvasPanelSlot>(BoostText->Slot)) { CSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f)); CSlot->SetAlignment(FVector2D(1.0f, 1.0f)); CSlot->SetOffsets(FMargin(-312.f, -112.f, -30.f, -80.f)); }
	BoostBar = NewObject<UProgressBar>(this);
	BoostBar->SetPercent(0.33f);
	BoostBar->SetFillColorAndOpacity(FLinearColor(0.3f, 0.85f, 1.0f));
	RootCanvas->AddChild(BoostBar);
	if (auto* CSlot = Cast<UCanvasPanelSlot>(BoostBar->Slot)) { CSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f)); CSlot->SetAlignment(FVector2D(1.0f, 1.0f)); CSlot->SetOffsets(FMargin(-310.f, -70.f, -30.f, -46.f)); }
	PlayerListWidget = NewObject<UVerticalBox>(this);
	RootCanvas->AddChild(PlayerListWidget);
	if (auto* CSlot = Cast<UCanvasPanelSlot>(PlayerListWidget->Slot))
	{
		CSlot->SetAnchors(FAnchors(0.55f, 0.15f, 0.95f, 0.5f));
		CSlot->SetAlignment(FVector2D(1.0f, 0.0f));
	}
	PlayerListText = NewObject<UTextBlock>(this);
	SetT(PlayerListText, TEXT(""));
	PlayerListWidget->AddChild(PlayerListText);
	PlayerListWidget->SetVisibility(ESlateVisibility::Collapsed);
	SetVisible(false);
}

TSharedRef<SWidget> UBFBFHudWidget::RebuildWidget()
{
	if (!bTreeBuilt) { BuildTree(); bTreeBuilt = true; }
	return Super::RebuildWidget();
}

void UBFBFHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

void UBFBFHudWidget::SetVisible(bool bVisible)
{
	if (RootCanvas) RootCanvas->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UBFBFHudWidget::UpdateHud()
{
	if (!GetWorld()) return;
	ABFGameState* GS = GetWorld()->GetGameState<ABFGameState>();
	if (!GS) return;
	SetT(ScoreText, FString::Printf(TEXT("Blau %d : %d Orange"), GS->ScoreBlue, GS->ScoreOrange));
	const int32 TotalSec = FMath::Max(0, FMath::CeilToInt(GS->TimeLeft));
	SetT(TimeText, FString::Printf(TEXT("%02d:%02d%s"), TotalSec / 60, TotalSec % 60, GS->bOvertime ? TEXT("  OT") : TEXT("")));
	ABFPlayerController* PC = OwningPC(this);
	ABFCarActor* Car = PC ? PC->LocalCar() : nullptr;
	if (Car)
	{
		SetT(BoostText, FString::Printf(TEXT("Boost %d"), int32(Car->SimBoost)));
		if (BoostBar) BoostBar->SetPercent(FMath::Clamp(Car->SimBoost / 100.f, 0.f, 1.f));
		SetT(SpeedText, FString::Printf(TEXT("%d km/h"), int32(Car->SimVel.Size() * 0.036f)));
	}
	else
	{
		SetT(BoostText, TEXT("Boost --"));
		if (BoostBar) BoostBar->SetPercent(0.f);
		SetT(SpeedText, TEXT("0 km/h"));
	}
	if (GS->MatchState == 1)
		SetT(BannerText, FString::Printf(TEXT("%d"), FMath::Max(1, FMath::CeilToInt(GS->Countdown))));
	else if (GS->MatchState == 3)
		SetT(BannerText, GS->LastGoalText);
	else if (GS->MatchState == 4)
		SetT(BannerText, GS->Winner == 0 ? TEXT("Blau gewinnt!") : (GS->Winner == 1 ? TEXT("Orange gewinnt!") : TEXT("Spiel beendet!")));
	else
		SetT(BannerText, TEXT(""));
	if (GS->bIsTraining)
		SetT(InfoText, FString::Printf(TEXT("Training: %d Tore / %d Versuche (Serie %d, Best %d)"), GS->TrainingGoals, GS->TrainingAttempts, GS->TrainingStreak, GS->TrainingBestStreak));
	else if (!GS->Message.IsEmpty())
		SetT(InfoText, GS->Message);
	if (PlayerListText)
	{
		FString List;
		for (const auto& P : GS->LobbyPlayers)
			List += FString::Printf(TEXT("%s%s %s (Ping %d)\n"), P.Team == 0 ? TEXT("[Blau] ") : TEXT("[Orange] "), P.bReady ? TEXT("*") : TEXT(" "), *P.Name, P.PingMs);
		SetT(PlayerListText, List);
	}
}

void UBFBFHudWidget::PlayUiSound()
{
	if (auto* BPC = OwningPC(this))
	{
		BPC->PlayProceduralSound(EBFfXKind::Beep, 0.6f, FVector::ZeroVector);
	}
}
