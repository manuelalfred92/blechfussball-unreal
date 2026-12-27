#pragma once
#include "CoreMinimal.h"
#include "BFSim.h"

// P10c - Eingabe-Cadence ohne Welt/Controller-Abhaengigkeit.
//
// Wird in jedem ABFPlayerController::Tick genau einmal mit dem frisch
// abgetasteten FBFInput gefuettert. Sie entscheidet, ob der aktuelle Tick
// einen (Netz-)Send ausloest, und liefert den zu sendenden Zustand:
//
// - Sendeintervall 1/BFConfig::TickRate (60 Hz) statt 0.05 s; der erste
//   Tick nach (Wieder-)Eintritt ins Match sendet sofort.
// - Hoechstens ein Send pro Controller-Tick, immer mit dem neuesten
//   abgetasteten Zustand (keine Burst-RPCs mit veraltetem Zustand).
// - Jump-Flanken-Latch: Eine steigende Jump-Flanke zwischen zwei Sends
//   wird gemerkt; der naechste Send liefert mindestens einmal
//   Jump=true, danach gilt wieder der aktuelle Haltezustand.
// - Bei !bInMatch werden Latch, vorheriger Jump-Zustand und Timer
//   zurueckgesetzt, sodass kein veralteter Edge ueber eine Match-
//   Unterbrechung hinweg durchschluetten kann.
struct FBFInputCadence
{
	// Standard: ein Send je Sim-Tick (60 Hz).
	FBFInputCadence() = default;
	explicit FBFInputCadence(float InIntervalSeconds)
		: IntervalSeconds(InIntervalSeconds)
	{
	}

	void Reset()
	{
		TimeUntilSend = 0.f;
		bPrevJump = false;
		bJumpEdgeLatched = false;
		bPhaseAnchored = false;
		CachedInput = FBFInput();
	}

	// Rueckgabe true: OutInput senden. Bei !bInMatch immer false.
	bool Tick(float DeltaSeconds, const FBFInput& Current, bool bInMatch, FBFInput& OutInput)
	{
		if (!bInMatch)
		{
			// Latch/Flanke zuruecksetzen; naechster Match-Tick sendet sofort.
			Reset();
			CachedInput = Current;
			return false;
		}
		CachedInput = Current;
		if (Current.Jump && !bPrevJump) bJumpEdgeLatched = true;
		bPrevJump = Current.Jump;

		TimeUntilSend -= FMath::Max(DeltaSeconds, 0.f);
		if (TimeUntilSend > 0.f) return false;

		OutInput = CachedInput;
		if (bJumpEdgeLatched)
		{
			OutInput.Jump = true;
			bJumpEdgeLatched = false;
		}
		// Erster Send nach (Wieder-)Eintritt: Phase am tatsaechlichen
		// Send-Zeitpunkt verankern (volles Intervall), statt den
		// bereits verstrichenen Delta-Phase-Rest mitzunehmen. Sonst
		// sendet ein Tick, der exakt auf der ersten Intervall-Frist
		// landet, zusaetzlich (120 Hz: 61 statt 60 Sends, Jump-Latch
		// waere frueher ausgeloest).
		if (!bPhaseAnchored)
		{
			TimeUntilSend = IntervalSeconds;
			bPhaseAnchored = true;
			return true;
		}
		// Danach akkumulieren statt zuruecksetzen: Der Phasenrest
		// (negatives TimeUntilSend nach einem Tick) bleibt erhalten,
		// damit bei Bildraten, die 60 nicht teilen (147/75/144 FPS),
		// ueber die Zeit weiterhin 60 Sends/s erreicht werden. Auf 0
		// klemmen, damit ein langer Frame (stark negatives
		// TimeUntilSend) keinen Dauer-Burst ausloest (max. ein
		// zusaetzlicher Send).
		TimeUntilSend += IntervalSeconds;
		if (TimeUntilSend < 0.f) TimeUntilSend = 0.f;
		return true;
	}

	float IntervalSeconds = 1.f / BFConfig::TickRate;
	float TimeUntilSend = 0.f; // <= 0: faellig (Startwert -> erster Tick sendet)
	bool bPhaseAnchored = false; // erster Send verankert die Phase (siehe Tick)
	bool bPrevJump = false;
	bool bJumpEdgeLatched = false;
	FBFInput CachedInput; // neuester abgetasteter Zustand (je Tick aktualisiert)
};
