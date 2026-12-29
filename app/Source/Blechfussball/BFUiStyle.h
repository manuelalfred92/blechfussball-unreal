#pragma once
#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Components/TextBlock.h"

// G5 (HUD-/Menue-Art): gemeinsame Palette, Platten- und Button-Pinsel fuer
// HUD (BFBFHudWidget) und Menues (BFMenuWidget). Reine Optik, keine Logik,
// keine Physik-/Netzaenderung.
namespace BFUi
{
	inline FLinearColor Navy(float A = 0.86f) { return FLinearColor(0.020f, 0.048f, 0.115f, A); }
	inline FLinearColor Cyan()                { return FLinearColor(0.35f, 0.90f, 1.00f, 1.0f); }
	inline FLinearColor Amber()               { return FLinearColor(1.00f, 0.85f, 0.30f, 1.0f); }
	inline FLinearColor TextLight()           { return FLinearColor(0.90f, 0.96f, 1.00f, 1.0f); }
	inline FLinearColor Edge(float A = 0.35f) { return FLinearColor(0.35f, 0.78f, 0.95f, A); }

	// Dunkle Platte mit abgerundeten Ecken und feiner Cyan-Kante
	// (Menue-Panels und HUD-Hintergruende).
	inline FSlateBrush PanelBrush(float Radius = 10.f, float FillAlpha = 0.86f)
	{
		return FSlateRoundedBoxBrush(Navy(FillAlpha), Radius, Edge(), 1.5f);
	}

	// Schaltflaeche: dunkelblau, Hover heller mit Cyan-Kante, gedrueckt
	// bernsteinfarben, deaktiviert gedimmt.
	inline FButtonStyle ButtonStyle()
	{
		FButtonStyle S;
		S.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.055f, 0.125f, 0.235f, 0.94f), 8.f, Edge(0.40f), 1.f));
		S.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.10f, 0.22f, 0.38f, 0.97f), 8.f, Cyan(), 1.5f));
		S.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.48f, 0.38f, 0.10f, 0.97f), 8.f, Amber(), 1.5f));
		S.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.05f, 0.08f, 0.13f, 0.70f), 8.f, Edge(0.20f), 1.f));
		S.SetNormalPadding(FMargin(18.f, 8.f, 18.f, 8.f));
		S.SetPressedPadding(FMargin(18.f, 9.f, 18.f, 7.f));
		return S;
	}

	// Dunkler Textschatten fuer Lesbarkeit auf hellem Rasen/Himmel.
	inline void Shadow(UTextBlock* T, float Opacity = 0.75f, float Offset = 2.f)
	{
		if (!T) return;
		T->SetShadowOffset(FVector2D(Offset * 0.75f, Offset));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.015f, 0.05f, Opacity));
	}
}
