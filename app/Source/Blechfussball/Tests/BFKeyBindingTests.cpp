// Tastenbelegung (Tastatur) - weltfrei/deterministisch (BFKeyBindings.h,
// BFBuildKeyboardAxes in BFInputMapping.h). Deckt Standardbelegung, Achsen-
// zuordnung, Umbelegung mit Tausch, Zurueckweisen unzulaessiger Tasten,
// Reset sowie das Einstellungs-Zeilenformat ab. Keine Welt, keine Datei.
#include "../BFInputMapping.h"
#include "../BFKeyBindings.h"
#include "Misc/AutomationTest.h"

static bool BFTestSameTable(const FBFKeyBindingTable& A, const FBFKeyBindingTable& B)
{
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		if (A.Keys[i] != B.Keys[i]) return false;
	}
	return true;
}

static bool BFTestAllDistinct(const FBFKeyBindingTable& T)
{
	for (int32 i = 0; i < BFKeyActionCount; ++i)
		for (int32 j = i + 1; j < BFKeyActionCount; ++j)
			if (T.Keys[i] == T.Keys[j]) return false;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFKeyBindingsTest, TEXT("Blechfussball.Input.KeyBindings"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFKeyBindingsTest::RunTest(const FString& Parameters)
{
	// Standardbelegung = bisherige feste Tastaturbelegung.
	{
		const FBFKeyBindingTable T;
		TestTrue(TEXT("Default Forward=W"), T.Get(EBFKeyAction::Forward) == EKeys::W);
		TestTrue(TEXT("Default Backward=S"), T.Get(EBFKeyAction::Backward) == EKeys::S);
		TestTrue(TEXT("Default SteerLeft=A"), T.Get(EBFKeyAction::SteerLeft) == EKeys::A);
		TestTrue(TEXT("Default SteerRight=D"), T.Get(EBFKeyAction::SteerRight) == EKeys::D);
		TestTrue(TEXT("Default Jump=SpaceBar"), T.Get(EBFKeyAction::Jump) == EKeys::SpaceBar);
		TestTrue(TEXT("Default Boost=LeftShift"), T.Get(EBFKeyAction::Boost) == EKeys::LeftShift);
		TestTrue(TEXT("Default Drift=LeftControl"), T.Get(EBFKeyAction::Drift) == EKeys::LeftControl);
		TestTrue(TEXT("Default RollLeft=Q"), T.Get(EBFKeyAction::RollLeft) == EKeys::Q);
		TestTrue(TEXT("Default RollRight=E"), T.Get(EBFKeyAction::RollRight) == EKeys::E);
		TestTrue(TEXT("Default BallCam=C"), T.Get(EBFKeyAction::BallCam) == EKeys::C);
		TestTrue(TEXT("Default Scoreboard=Tab"), T.Get(EBFKeyAction::Scoreboard) == EKeys::Tab);
		TestTrue(TEXT("Default ResetBall=R"), T.Get(EBFKeyAction::ResetBall) == EKeys::R);
		TestTrue(TEXT("Default ResetCar=T"), T.Get(EBFKeyAction::ResetCar) == EKeys::T);
		TestTrue(TEXT("13 Aktionen, alle Tasten eindeutig"), BFKeyActionCount == 13 && BFTestAllDistinct(T));
	}

	// Tastatur-Achsen aus der Tabelle (Standardbelegung) - Vorzeichen wie bisher.
	{
		const FBFKeyBindingTable T;
		FBFKeyboardAxes Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::W; });
		TestTrue(TEXT("W -> Throttle/Pitch +1"), Kb.Throttle == 1.f && Kb.Pitch == 1.f && Kb.Steer == 0.f && Kb.Yaw == 0.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::S; });
		TestTrue(TEXT("S -> Throttle/Pitch -1"), Kb.Throttle == -1.f && Kb.Pitch == -1.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::D; });
		TestTrue(TEXT("D -> Steer/Yaw +1"), Kb.Steer == 1.f && Kb.Yaw == 1.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::A; });
		TestTrue(TEXT("A -> Steer/Yaw -1"), Kb.Steer == -1.f && Kb.Yaw == -1.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::E; });
		TestTrue(TEXT("E -> Roll/AirRoll +1"), Kb.Roll == 1.f && Kb.AirRoll == 1.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::Q; });
		TestTrue(TEXT("Q -> Roll/AirRoll -1"), Kb.Roll == -1.f && Kb.AirRoll == -1.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::SpaceBar; });
		TestTrue(TEXT("Leertaste -> Jump"), Kb.bJump && !Kb.bBoost && !Kb.bDrift);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::LeftShift; });
		TestTrue(TEXT("LeftShift -> Boost"), Kb.bBoost && !Kb.bJump && !Kb.bDrift);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::LeftControl; });
		TestTrue(TEXT("LeftControl -> Drift"), Kb.bDrift && !Kb.bJump && !Kb.bBoost);
		// W und S gleichzeitig -> Throttle 0 (wie bisher).
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::W || K == EKeys::S; });
		TestTrue(TEXT("W+S -> Throttle 0"), Kb.Throttle == 0.f && Kb.Pitch == 0.f);
		// Zufallstaste (C) bewegt keine Achse/Button.
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::C || K == EKeys::Tab; });
		TestTrue(TEXT("C/Tab -> keine Fahr-Achse"), Kb.Throttle == 0.f && Kb.Steer == 0.f && Kb.Roll == 0.f && !Kb.bJump && !Kb.bBoost && !Kb.bDrift);
	}

	// Umbelegung wirkt in der Achsbildung; alte Taste loest nichts mehr aus.
	{
		FBFKeyBindingTable T;
		FString Msg;
		TestTrue(TEXT("Set Forward=Up"), BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::Up, &Msg));
		TestTrue(TEXT("Forward=Up"), T.Get(EBFKeyAction::Forward) == EKeys::Up);
		TestTrue(TEXT("Meldung nicht leer"), !Msg.IsEmpty());
		TestTrue(TEXT("alle Tasten weiter eindeutig"), BFTestAllDistinct(T));
		FBFKeyboardAxes Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::Up; });
		TestTrue(TEXT("Up -> Throttle/Pitch +1"), Kb.Throttle == 1.f && Kb.Pitch == 1.f);
		Kb = BFBuildKeyboardAxes(T, [](const FKey& K) { return K == EKeys::W; });
		TestTrue(TEXT("W (alt) -> keine Eingabe mehr"), Kb.Throttle == 0.f && Kb.Pitch == 0.f);
	}

	// Sondertasten aus der Tabelle (C/Tab/R/T) sind umbelegbar.
	{
		const FBFKeyBindingTable T;
		TestTrue(TEXT("BallCam=C, Scoreboard=Tab, ResetBall=R, ResetCar=T"),
			T.Get(EBFKeyAction::BallCam) == EKeys::C && T.Get(EBFKeyAction::Scoreboard) == EKeys::Tab
			&& T.Get(EBFKeyAction::ResetBall) == EKeys::R && T.Get(EBFKeyAction::ResetCar) == EKeys::T);
	}

	// Bereits belegte Taste -> Tausch mit der anderen Aktion.
	{
		FBFKeyBindingTable T;
		FString Msg;
		TestTrue(TEXT("Set Forward=S (belegt)"), BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::S, &Msg));
		TestTrue(TEXT("Forward=S, Backward=W"), T.Get(EBFKeyAction::Forward) == EKeys::S && T.Get(EBFKeyAction::Backward) == EKeys::W);
		TestTrue(TEXT("alle Tasten eindeutig nach Tausch"), BFTestAllDistinct(T));
		TestTrue(TEXT("Tauschmeldung"), Msg.Contains(TEXT("getauscht")));
		TestTrue(TEXT("Set RollLeft=E (belegt)"), BFSetKeyBinding(T, EBFKeyAction::RollLeft, EKeys::E, &Msg));
		TestTrue(TEXT("RollLeft=E, RollRight=Q"), T.Get(EBFKeyAction::RollLeft) == EKeys::E && T.Get(EBFKeyAction::RollRight) == EKeys::Q);
		TestTrue(TEXT("alle Tasten eindeutig nach zweitem Tausch"), BFTestAllDistinct(T));
		// Gleiche Taste nochmal setzen aendert nichts.
		const FBFKeyBindingTable Before = T;
		TestTrue(TEXT("Set Forward=S (gleich)"), BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::S, &Msg));
		TestTrue(TEXT("Tabelle unveraendert"), BFTestSameTable(T, Before));
	}

	// Unzulaessige Tasten: Esc bleibt Pause, keine Gamepad-/Maus-/Fantasietasten.
	{
		FBFKeyBindingTable T;
		const FBFKeyBindingTable Before = T;
		FString Msg;
		TestTrue(TEXT("Esc abgelehnt"), !BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::Escape, &Msg) && !Msg.IsEmpty());
		TestTrue(TEXT("Gamepad-Taste abgelehnt"), !BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::Gamepad_FaceButton_Bottom, &Msg));
		TestTrue(TEXT("Maus-Taste abgelehnt"), !BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::LeftMouseButton, &Msg));
		TestTrue(TEXT("Unbekannte Taste abgelehnt"), !BFSetKeyBinding(T, EBFKeyAction::Forward, FKey(TEXT("NotAKey")), &Msg));
		TestTrue(TEXT("Tabelle nach Ablehnungen unveraendert"), BFTestSameTable(T, Before));
		TestTrue(TEXT("W zulaessig"), BFIsRebindableKey(EKeys::W));
		TestTrue(TEXT("LeftShift zulaessig"), BFIsRebindableKey(EKeys::LeftShift));
		TestTrue(TEXT("Tab zulaessig"), BFIsRebindableKey(EKeys::Tab));
		TestTrue(TEXT("Esc nicht zulaessig"), !BFIsRebindableKey(EKeys::Escape));
	}

	// Standard wiederherstellen.
	{
		FBFKeyBindingTable T;
		BFSetKeyBinding(T, EBFKeyAction::Forward, EKeys::Up);
		BFSetKeyBinding(T, EBFKeyAction::Jump, EKeys::F);
		T.ResetDefaults();
		TestTrue(TEXT("ResetDefaults = Standard"), BFTestSameTable(T, FBFKeyBindingTable()));
	}

	// Kennungen und Tastennamen.
	{
		for (int32 i = 0; i < BFKeyActionCount; ++i)
		{
			const EBFKeyAction A = static_cast<EBFKeyAction>(i);
			EBFKeyAction Out = EBFKeyAction::Count;
			TestTrue(TEXT("Id -> Aktion"), BFKeyActionFromId(BFKeyActionId(A), Out) && Out == A);
			TestTrue(TEXT("Label nicht leer"), FCString::Strlen(BFKeyActionLabel(A)) > 0);
		}
		EBFKeyAction Out;
		TestTrue(TEXT("Unbekannte Id"), !BFKeyActionFromId(TEXT("Nope"), Out));
		FKey K;
		TestTrue(TEXT("Name SpaceBar"), BFKeyNameToKey(TEXT("SpaceBar"), K) && K == EKeys::SpaceBar);
		TestTrue(TEXT("Name Escape abgelehnt"), !BFKeyNameToKey(TEXT("Escape"), K));
		TestTrue(TEXT("Name Gamepad_LeftX abgelehnt"), !BFKeyNameToKey(TEXT("Gamepad_LeftX"), K));
		TestTrue(TEXT("Name leer/Unsinn abgelehnt"), !BFKeyNameToKey(TEXT(""), K) && !BFKeyNameToKey(TEXT("GibtEsNicht"), K));
		TestTrue(TEXT("Anzeige Leertaste"), BFKeyDisplayName(EKeys::SpaceBar) == TEXT("Leertaste"));
		TestTrue(TEXT("Anzeige W"), BFKeyDisplayName(EKeys::W) == TEXT("W"));
		TestTrue(TEXT("Anzeige Shift links"), BFKeyDisplayName(EKeys::LeftShift) == TEXT("Shift links"));
	}

	// Zeilenformat fuer blechfussball_settings.txt.
	{
		FBFKeyBindingTable Saved;
		BFSetKeyBinding(Saved, EBFKeyAction::Forward, EKeys::Up);
		BFSetKeyBinding(Saved, EBFKeyAction::Jump, EKeys::F);
		const FString Text = BFSerializeKeyBindings(Saved);
		TestTrue(TEXT("Zeile Key.Forward=Up"), Text.Contains(TEXT("Key.Forward=Up")));
		TestTrue(TEXT("Zeile Key.Jump=F"), Text.Contains(TEXT("Key.Jump=F")));
		TestTrue(TEXT("Zeile Key.Scoreboard=Tab"), Text.Contains(TEXT("Key.Scoreboard=Tab")));

		// Zuruecklesen aus den Zeilen (wie BFSettingsData::Load).
		FBFKeyBindingTable Loaded;
		Loaded.ResetDefaults();
		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), false);
		for (const FString& Line : Lines)
		{
			FString LineKey, LineValue;
			if (Line.Split(TEXT("="), &LineKey, &LineValue))
			{
				TestTrue(TEXT("Key-Zeile erkannt"), BFApplyKeyBindingLine(LineKey, LineValue, Loaded));
			}
		}
		TestTrue(TEXT("Hin- und Rueckweg gleich"), BFTestSameTable(Saved, Loaded));

		// Einzelne Zeilen: fremde Zeilen unberuehrt, ungueltiger Wert laesst Standard.
		FBFKeyBindingTable T;
		TestTrue(TEXT("Fremde Zeile -> false"), !BFApplyKeyBindingLine(TEXT("PlayerName"), TEXT("Max"), T));
		TestTrue(TEXT("Unbekannte Aktion -> false"), !BFApplyKeyBindingLine(TEXT("Key.Nope"), TEXT("W"), T));
		TestTrue(TEXT("Key.Jump=F uebernommen"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT("F"), T) && T.Get(EBFKeyAction::Jump) == EKeys::F);
		TestTrue(TEXT("Key.Jump=Escape ungueltig -> unveraendert"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT("Escape"), T) && T.Get(EBFKeyAction::Jump) == EKeys::F);
		TestTrue(TEXT("Key.Boost=W tauscht mit Vorwaerts"), BFApplyKeyBindingLine(TEXT("Key.Boost"), TEXT("W"), T)
			&& T.Get(EBFKeyAction::Boost) == EKeys::W && T.Get(EBFKeyAction::Forward) == EKeys::LeftShift && BFTestAllDistinct(T));
	}
	return true;
}
