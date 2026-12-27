// P10c - Eingabe-Cadence (BFInputCadence, weltfrei/deterministisch).
// Treiber simuliert Controller-Ticks mit festem Delta und zaehlt Sends.
#include "../BFInputCadence.h"
#include "Misc/AutomationTest.h"

namespace
{
	FBFInput MakeJumpInput(bool bJump)
	{
		FBFInput In;
		In.Jump = bJump;
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputCadence60, TEXT("Blechfussball.Input.Cadence60"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFInputCadence60::RunTest(const FString& Parameters)
{
	// Beharrungszustand bei 60 Controller-Ticks/s: 60 Sends/s.
	{
		FBFInputCadence Cadence;
		int32 Sends = 0;
		bool bFirstTickSent = false;
		for (int32 i = 0; i < 60; ++i)
		{
			FBFInput Out;
			if (Cadence.Tick(1.f / 60.f, FBFInput(), true, Out))
			{
				if (i == 0) bFirstTickSent = true;
				++Sends;
			}
		}
		TestTrue(TEXT("Erster Tick sendet sofort"), bFirstTickSent);
		TestEqual(TEXT("60 Ticks @ 60 Hz -> 60 Sends"), Sends, 60);
	}
	// Bei 120 Controller-Ticks/s: weiterhin 60 Sends/s (alle 2. Tick).
	{
		FBFInputCadence Cadence;
		int32 Sends = 0;
		for (int32 i = 0; i < 120; ++i)
		{
			FBFInput Out;
			if (Cadence.Tick(1.f / 120.f, FBFInput(), true, Out)) ++Sends;
		}
		TestEqual(TEXT("120 Ticks @ 120 Hz -> 60 Sends"), Sends, 60);
	}
	// Bildraten, die 60 nicht teilen: durch Akkumulation weiterhin
	// 60 Sends/s ueber 1 s (zuvor: 147 FPS -> 49 Hz, 75 FPS -> 37,5 Hz).
	for (const int32 Fps : { 147, 75, 144 })
	{
		FBFInputCadence Cadence;
		int32 Sends = 0;
		for (int32 i = 0; i < Fps; ++i)
		{
			FBFInput Out;
			if (Cadence.Tick(1.f / Fps, FBFInput(), true, Out)) ++Sends;
		}
		TestTrue(FString::Printf(TEXT("%d Ticks @ %d Hz -> 60 Sends (+/-1)"), Fps, Fps), Sends >= 59 && Sends <= 61);
	}
	// Langer Frame: kein Dauer-Burst. Ein 0.5-s-Tick sendet (erster
	// Tick), danach duerfen bei 147 Hz in 10 weiteren Ticks hoechstens
	// ca. 4 Sends folgen (Akkumulator resettet statt aufzufangen).
	{
		FBFInputCadence Cadence;
		FBFInput Out;
		TestTrue(TEXT("Langer Frame (0.5 s) sendet"), Cadence.Tick(0.5f, FBFInput(), true, Out));
		int32 SendsAfterHitch = 0;
		for (int32 i = 0; i < 10; ++i)
			if (Cadence.Tick(1.f / 147.f, FBFInput(), true, Out)) ++SendsAfterHitch;
		TestTrue(TEXT("Nach langem Frame kein Dauer-Burst (<=6 Sends in 10 Ticks @ 147 Hz)"), SendsAfterHitch <= 6);
	}
	// Intervall ist 1/BFConfig::TickRate.
	TestTrue(TEXT("IntervalSeconds = 1/TickRate"), FMath::IsNearlyEqual(FBFInputCadence().IntervalSeconds, 1.f / BFConfig::TickRate, 1e-6f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputJumpEdgeAndHold, TEXT("Blechfussball.Input.JumpEdgeAndHold"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFInputJumpEdgeAndHold::RunTest(const FString& Parameters)
{
	// Druecken + Loslassen zwischen zwei Sends (120-Hz-Ticks, 60-Hz-Sends):
	// genau ein Send mit Jump=true, danach wieder Haltezustand (false).
	{
		FBFInputCadence Cadence;
		TArray<bool> SentJump;
		// Tick 1: Send (Jump=false); Tick 2: nicht faellig, Jump=true (Latch);
		// Tick 3: Send (Jump=false, Latch -> Jump=true); Tick 4: nicht faellig.
		const bool Sequence[] = { false, true, false, false };
		for (bool Down : Sequence)
		{
			FBFInput Out;
			if (Cadence.Tick(1.f / 120.f, MakeJumpInput(Down), true, Out)) SentJump.Add(Out.Jump);
		}
		// Tick 1 Send, Tick 2 nicht, Tick 3 Send, Tick 4 nicht faellig
		// (Timer 1/60 - 1/120 = 1/120 > 0).
		TestEqual(TEXT("4 Ticks @ 120 Hz -> 2 Sends"), SentJump.Num(), 2);
		if (SentJump.Num() == 2)
		{
			TestTrue(TEXT("Erster Send: Jump=false"), !SentJump[0]);
			TestTrue(TEXT("Latch: naechster Send Jump=true (genau einmal)"), SentJump[1]);
		}
		int32 JumpSends = 0;
		for (bool J : SentJump) if (J) ++JumpSends;
		TestEqual(TEXT("Genau ein Jump=true-Send"), JumpSends, 1);
	}
	// Halten 0.2 s bei 60 Hz: 12 Sends, alle mit Jump=true; danach false.
	{
		FBFInputCadence Cadence;
		int32 JumpSends = 0;
		int32 TotalSends = 0;
		for (int32 i = 0; i < 12; ++i)
		{
			FBFInput Out;
			if (Cadence.Tick(1.f / 60.f, MakeJumpInput(true), true, Out))
			{
				++TotalSends;
				if (Out.Jump) ++JumpSends;
			}
		}
		TestEqual(TEXT("0.2 s Halten @ 60 Hz -> 12 Sends"), TotalSends, 12);
		TestEqual(TEXT("0.2 s Halten -> 12 Sends mit Jump=true"), JumpSends, 12);
		FBFInput Out;
		if (Cadence.Tick(1.f / 60.f, MakeJumpInput(false), true, Out))
			TestTrue(TEXT("Nach Loslassen: Jump=false"), !Out.Jump);
		else
			TestTrue(TEXT("Nach Loslassen: Send faellig"), false);
	}
	// !bInMatch setzt Latch zurueck: ein Edge ausserhalb des Matches darf
	// nicht beim naechsten Match-Send auftauchen.
	{
		FBFInputCadence Cadence;
		FBFInput Out;
		Cadence.Tick(1.f / 120.f, MakeJumpInput(true), true, Out);  // Send, Edge gesehen
		Cadence.Tick(1.f / 120.f, MakeJumpInput(true), false, Out); // ausser Match: Reset
		bool bSent = Cadence.Tick(1.f / 60.f, MakeJumpInput(false), true, Out);
		TestTrue(TEXT("Nach Reset sendet erster Match-Tick sofort"), bSent);
		TestTrue(TEXT("Nach !bInMatch-Reset: kein alter Jump-Latch"), !Out.Jump);
	}
	return true;
}
