#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

// Tasten-/Controllerbelegung (Nutzerauftrag 28.12.2026: aenderbar fuer
// Tastatur UND Controller, Mehrfachbelegung, Freeroll links/rechts).
// Weltfrei und deterministisch testbar (Automation: Blechfussball.Input.KeyBindings).
//
// Regeln:
// - Jede Aktion kann bis zu BFMaxBindingsPerAction Belegungen haben
//   (Mehrfachbelegung: z. B. Boost auf Shift links + Maustaste/Taste).
// - Dieselbe Taste/Button/Achse darf gleichzeitig mehrere Aktionen ausloesen
//   (keine Tausch-Regel, keine Konfliktpruefung).
// - Tastatur-Aktionen nehmen Tastaturtasten und Maustasten (links, rechts,
//   Mitte, Daumentasten 1/2) an, Controller-Aktionen nur
//   Gamepad-Tasten/Achsen. Gemeinsame Aktionen (Freeroll links/rechts) nehmen
//   beides an (Standard: Tastatur Q/E, Controller LB/RB). Mausachsen
//   (MouseX/MouseY) und das Mausrad sind keine belegbaren Tasten.
// - Esc (Tastatur) und Start (Gamepad_Special_Right) bleiben fest fuer Pause.
// - Freeroll links/rechts rollt das Auto in der Luft um die Laengsachse
//   (wie Rocket-League-Air-Roll-Links/Rechts) und wirkt zusaetzlich zur
//   Air-Roll-Taste (halten: linker Stick rollt). Der rechte Stick gehoert fest
//   der Kamera (P16) und ist fuer Air-Roll nicht belegbar.
// - Gespeichert wird je Aktion eine Zeile "Key.<Id>=<Name>,<Name>,..." in
//   blechfussball_settings.txt (BFSettings.cpp). Alte Einzelwerte und die
//   frueheren Ids RollLeft/RollRight werden weiter gelesen.

inline constexpr int32 BFMaxBindingsPerAction = 3;

enum class EBFKeyAction : uint8
{
	// Tastatur
	Forward = 0,   // W  Gas
	Backward,      // S  Bremse / Rueckwaerts
	SteerLeft,     // A  Lenken links
	SteerRight,    // D  Lenken rechts
	Jump,          // Leertaste
	Boost,         // Shift links
	Drift,         // Strg links
	BallCam,       // C  Ballkamera
	Scoreboard,    // Tab Spielerliste
	ResetBall,     // R  Ball zuruecksetzen (Training)
	ResetCar,      // T  Auto zuruecksetzen (Training)
	// Freeroll (Tastatur + Controller)
	FreeRollLeft,  // Q / LB
	FreeRollRight, // E / RB
	// Controller (Gamepad)
	PadThrottle,   // RT Gas
	PadBrake,      // LT Bremse / Rueckwaerts
	PadSteer,      // LeftX Lenken/Gieren
	PadPitch,      // LeftY Nicken
	PadRoll,       // X halten: linker Stick rollt statt zu gieren (Air-Roll)
	PadJump,       // A
	PadBoost,      // B
	PadDrift,      // X
	PadBallCam,    // Y
	Count
};

inline constexpr int32 BFKeyActionCount = static_cast<int32>(EBFKeyAction::Count);

inline bool BFKeyActionValid(EBFKeyAction Action)
{
	const int32 Index = static_cast<int32>(Action);
	return Index >= 0 && Index < BFKeyActionCount;
}

inline bool BFIsSharedKeyAction(EBFKeyAction Action)
{
	return Action == EBFKeyAction::FreeRollLeft || Action == EBFKeyAction::FreeRollRight;
}

inline bool BFIsGamepadKeyAction(EBFKeyAction Action)
{
	return Action >= EBFKeyAction::PadThrottle && Action <= EBFKeyAction::PadBallCam;
}

// Kennung fuer die Einstellungsdatei (stabil, unabhaengig von der Anzeige).
inline const TCHAR* BFKeyActionId(EBFKeyAction Action)
{
	switch (Action)
	{
	case EBFKeyAction::Forward: return TEXT("Forward");
	case EBFKeyAction::Backward: return TEXT("Backward");
	case EBFKeyAction::SteerLeft: return TEXT("SteerLeft");
	case EBFKeyAction::SteerRight: return TEXT("SteerRight");
	case EBFKeyAction::Jump: return TEXT("Jump");
	case EBFKeyAction::Boost: return TEXT("Boost");
	case EBFKeyAction::Drift: return TEXT("Drift");
	case EBFKeyAction::BallCam: return TEXT("BallCam");
	case EBFKeyAction::Scoreboard: return TEXT("Scoreboard");
	case EBFKeyAction::ResetBall: return TEXT("ResetBall");
	case EBFKeyAction::ResetCar: return TEXT("ResetCar");
	case EBFKeyAction::FreeRollLeft: return TEXT("FreeRollLeft");
	case EBFKeyAction::FreeRollRight: return TEXT("FreeRollRight");
	case EBFKeyAction::PadThrottle: return TEXT("PadThrottle");
	case EBFKeyAction::PadBrake: return TEXT("PadBrake");
	case EBFKeyAction::PadSteer: return TEXT("PadSteer");
	case EBFKeyAction::PadPitch: return TEXT("PadPitch");
	// Neue Kennung (P16): alte Zeilen "Key.PadRoll=Gamepad_RightX" verfallen.
	case EBFKeyAction::PadRoll: return TEXT("PadAirRoll");
	case EBFKeyAction::PadJump: return TEXT("PadJump");
	case EBFKeyAction::PadBoost: return TEXT("PadBoost");
	case EBFKeyAction::PadDrift: return TEXT("PadDrift");
	case EBFKeyAction::PadBallCam: return TEXT("PadBallCam");
	default: return TEXT("");
	}
}

inline bool BFKeyActionFromId(const FString& Id, EBFKeyAction& OutAction)
{
	// Fruehere Ids der Tastatur-Air-Rolls (jetzt gemeinsame Freeroll-Aktionen).
	if (Id.Equals(TEXT("RollLeft"), ESearchCase::IgnoreCase)) { OutAction = EBFKeyAction::FreeRollLeft; return true; }
	if (Id.Equals(TEXT("RollRight"), ESearchCase::IgnoreCase)) { OutAction = EBFKeyAction::FreeRollRight; return true; }
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
		if (Id.Equals(BFKeyActionId(Action), ESearchCase::IgnoreCase))
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

// Anzeigename der Aktion (deutsch, fuer Menue und Steuerungsliste).
inline const TCHAR* BFKeyActionLabel(EBFKeyAction Action)
{
	switch (Action)
	{
	case EBFKeyAction::Forward: return TEXT("Vorwärts (Gas)");
	case EBFKeyAction::Backward: return TEXT("Rückwärts (Bremse)");
	case EBFKeyAction::SteerLeft: return TEXT("Links lenken");
	case EBFKeyAction::SteerRight: return TEXT("Rechts lenken");
	case EBFKeyAction::Jump: return TEXT("Springen");
	case EBFKeyAction::Boost: return TEXT("Boost");
	case EBFKeyAction::Drift: return TEXT("Drift / Handbremse");
	case EBFKeyAction::BallCam: return TEXT("Ballkamera");
	case EBFKeyAction::Scoreboard: return TEXT("Spielerliste");
	case EBFKeyAction::ResetBall: return TEXT("Ball zurücksetzen");
	case EBFKeyAction::ResetCar: return TEXT("Auto zurücksetzen");
	case EBFKeyAction::FreeRollLeft: return TEXT("Freeroll links");
	case EBFKeyAction::FreeRollRight: return TEXT("Freeroll rechts");
	case EBFKeyAction::PadThrottle: return TEXT("Gas (RT)");
	case EBFKeyAction::PadBrake: return TEXT("Bremse / Rückwärts (LT)");
	case EBFKeyAction::PadSteer: return TEXT("Lenken / Gieren (Achse)");
	case EBFKeyAction::PadPitch: return TEXT("Nicken (Achse)");
	case EBFKeyAction::PadRoll: return TEXT("Air-Roll (halten + linker Stick)");
	case EBFKeyAction::PadJump: return TEXT("Springen");
	case EBFKeyAction::PadBoost: return TEXT("Boost");
	case EBFKeyAction::PadDrift: return TEXT("Drift / Handbremse");
	case EBFKeyAction::PadBallCam: return TEXT("Ballkamera");
	default: return TEXT("");
	}
}

// Standardtaste je Aktion und Platz (Platz 0 = Standard, weitere = Zusatz).
inline FKey BFKeyDefault(EBFKeyAction Action, int32 Slot = 0)
{
	if (Slot == 1)
	{
		switch (Action)
		{
		case EBFKeyAction::FreeRollLeft: return EKeys::Gamepad_LeftShoulder;
		case EBFKeyAction::FreeRollRight: return EKeys::Gamepad_RightShoulder;
		default: return EKeys::Invalid;
		}
	}
	if (Slot != 0) return EKeys::Invalid;
	switch (Action)
	{
	case EBFKeyAction::Forward: return EKeys::W;
	case EBFKeyAction::Backward: return EKeys::S;
	case EBFKeyAction::SteerLeft: return EKeys::A;
	case EBFKeyAction::SteerRight: return EKeys::D;
	case EBFKeyAction::Jump: return EKeys::SpaceBar;
	case EBFKeyAction::Boost: return EKeys::LeftShift;
	case EBFKeyAction::Drift: return EKeys::LeftControl;
	case EBFKeyAction::BallCam: return EKeys::C;
	case EBFKeyAction::Scoreboard: return EKeys::Tab;
	case EBFKeyAction::ResetBall: return EKeys::R;
	case EBFKeyAction::ResetCar: return EKeys::T;
	case EBFKeyAction::FreeRollLeft: return EKeys::Q;
	case EBFKeyAction::FreeRollRight: return EKeys::E;
	case EBFKeyAction::PadThrottle: return EKeys::Gamepad_RightTrigger;
	case EBFKeyAction::PadBrake: return EKeys::Gamepad_LeftTrigger;
	case EBFKeyAction::PadSteer: return EKeys::Gamepad_LeftX;
	case EBFKeyAction::PadPitch: return EKeys::Gamepad_LeftY;
	case EBFKeyAction::PadRoll: return EKeys::Gamepad_FaceButton_Left;
	case EBFKeyAction::PadJump: return EKeys::Gamepad_FaceButton_Bottom;
	case EBFKeyAction::PadBoost: return EKeys::Gamepad_FaceButton_Right;
	case EBFKeyAction::PadDrift: return EKeys::Gamepad_FaceButton_Left;
	case EBFKeyAction::PadBallCam: return EKeys::Gamepad_FaceButton_Top;
	default: return EKeys::Invalid;
	}
}

// Maus-Tasten, die als Tastatur-Eingabe belegt werden duerfen (Issue #1:
// linke/rechte Maustaste in der Belegung). Achsen (MouseX/MouseY) und das
// Mausrad sind keine Tasten.
inline bool BFIsMouseButtonKey(const FKey& Key)
{
	return Key == EKeys::LeftMouseButton || Key == EKeys::RightMouseButton
		|| Key == EKeys::MiddleMouseButton || Key == EKeys::ThumbMouseButton
		|| Key == EKeys::ThumbMouseButton2;
}

// Darf diese Taste einer Tastatur-Aktion zugewiesen werden? Gueltige
// Tastaturtasten und Maustasten; Esc bleibt Pause.
inline bool BFIsRebindableKey(const FKey& Key)
{
	if (!Key.IsValid()) return false;
	if (Key == EKeys::Escape) return false;
	if (BFIsMouseButtonKey(Key)) return true;
	if (!Key.IsBindableToActions()) return false;
	return Key.GetMenuCategory() == EKeys::NAME_KeyboardCategory;
}

// Darf diese Gamepad-Taste/Achse einer Controller-Aktion zugewiesen werden?
// Start (Gamepad_Special_Right) bleibt fest fuer Pause.
inline bool BFIsRebindablePadKey(const FKey& Key)
{
	if (!Key.IsValid()) return false;
	if (Key == EKeys::Gamepad_Special_Right) return false;
	return Key.IsGamepadKey();
}

// Achs-Tasten des Controllers (Sticks/Trigger), die analog gelesen werden.
inline bool BFIsGamepadAxisKey(const FKey& Key)
{
	return Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY
		|| Key == EKeys::Gamepad_RightX || Key == EKeys::Gamepad_RightY
		|| Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_RightTrigger
		|| Key == EKeys::Gamepad_LeftTriggerAxis || Key == EKeys::Gamepad_RightTriggerAxis;
}

inline bool BFIsKeyAllowedForAction(EBFKeyAction Action, const FKey& Key)
{
	if (!BFKeyActionValid(Action)) return false;
	// Air-Roll ist eine Haltetaste: Stick-Achsen ergeben keinen Sinn.
	if (Action == EBFKeyAction::PadRoll && (Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY
		|| Key == EKeys::Gamepad_RightX || Key == EKeys::Gamepad_RightY)) return false;
	if (BFIsGamepadKeyAction(Action)) return BFIsRebindablePadKey(Key);
	if (BFIsSharedKeyAction(Action)) return BFIsRebindableKey(Key) || BFIsRebindablePadKey(Key);
	return BFIsRebindableKey(Key);
}

// Lesbarer Name (deutsch fuer Sondertasten/Gamepad, sonst Engine-Kurzname).
inline FString BFKeyDisplayName(const FKey& Key)
{
	if (!Key.IsValid()) return TEXT("?");
	// Tastatur
	if (Key == EKeys::SpaceBar) return TEXT("Leertaste");
	if (Key == EKeys::LeftShift) return TEXT("Shift links");
	if (Key == EKeys::RightShift) return TEXT("Shift rechts");
	if (Key == EKeys::LeftControl) return TEXT("Strg links");
	if (Key == EKeys::RightControl) return TEXT("Strg rechts");
	if (Key == EKeys::LeftAlt) return TEXT("Alt links");
	if (Key == EKeys::RightAlt) return TEXT("Alt rechts");
	if (Key == EKeys::Escape) return TEXT("Esc");
	if (Key == EKeys::Tab) return TEXT("Tab");
	if (Key == EKeys::Up) return TEXT("Pfeil hoch");
	if (Key == EKeys::Down) return TEXT("Pfeil runter");
	if (Key == EKeys::Left) return TEXT("Pfeil links");
	if (Key == EKeys::Right) return TEXT("Pfeil rechts");
	if (Key == EKeys::Enter) return TEXT("Enter");
	if (Key == EKeys::BackSpace) return TEXT("Rücktaste");
	if (Key == EKeys::CapsLock) return TEXT("Feststelltaste");
	if (Key == EKeys::Delete) return TEXT("Entf");
	// Maus
	if (Key == EKeys::LeftMouseButton) return TEXT("Maus links");
	if (Key == EKeys::RightMouseButton) return TEXT("Maus rechts");
	if (Key == EKeys::MiddleMouseButton) return TEXT("Maus Mitte");
	if (Key == EKeys::ThumbMouseButton) return TEXT("Maus 4");
	if (Key == EKeys::ThumbMouseButton2) return TEXT("Maus 5");
	// Gamepad
	if (Key == EKeys::Gamepad_FaceButton_Bottom) return TEXT("A");
	if (Key == EKeys::Gamepad_FaceButton_Right) return TEXT("B");
	if (Key == EKeys::Gamepad_FaceButton_Left) return TEXT("X");
	if (Key == EKeys::Gamepad_FaceButton_Top) return TEXT("Y");
	if (Key == EKeys::Gamepad_LeftShoulder) return TEXT("LB");
	if (Key == EKeys::Gamepad_RightShoulder) return TEXT("RB");
	if (Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_LeftTriggerAxis) return TEXT("LT");
	if (Key == EKeys::Gamepad_RightTrigger || Key == EKeys::Gamepad_RightTriggerAxis) return TEXT("RT");
	if (Key == EKeys::Gamepad_LeftX) return TEXT("Linker Stick X");
	if (Key == EKeys::Gamepad_LeftY) return TEXT("Linker Stick Y");
	if (Key == EKeys::Gamepad_RightX) return TEXT("Rechter Stick X");
	if (Key == EKeys::Gamepad_RightY) return TEXT("Rechter Stick Y");
	if (Key == EKeys::Gamepad_LeftThumbstick) return TEXT("L3 (Stick-Klick)");
	if (Key == EKeys::Gamepad_RightThumbstick) return TEXT("R3 (Stick-Klick)");
	if (Key == EKeys::Gamepad_Special_Left) return TEXT("Back");
	if (Key == EKeys::Gamepad_Special_Right) return TEXT("Start");
	if (Key == EKeys::Gamepad_DPad_Up) return TEXT("D-Pad hoch");
	if (Key == EKeys::Gamepad_DPad_Down) return TEXT("D-Pad runter");
	if (Key == EKeys::Gamepad_DPad_Left) return TEXT("D-Pad links");
	if (Key == EKeys::Gamepad_DPad_Right) return TEXT("D-Pad rechts");
	return Key.GetDisplayName(false).ToString();
}

// FKey-Name aus der Einstellungsdatei -> Taste (Tastatur oder Gamepad, ohne die
// fest reservierten Esc/Start). Die Aktionspruefung macht BFIsKeyAllowedForAction.
inline bool BFKeyNameToKey(const FString& Name, FKey& OutKey)
{
	if (Name.IsEmpty()) return false;
	const FName KeyName(*Name);
	const FKey Key(KeyName);
	if (!BFIsRebindableKey(Key) && !BFIsRebindablePadKey(Key)) return false;
	OutKey = Key;
	return true;
}

struct FBFKeyBindingTable
{
	FKey Keys[BFKeyActionCount][BFMaxBindingsPerAction];

	FBFKeyBindingTable() { ResetDefaults(); }

	void ResetDefaults()
	{
		for (int32 i = 0; i < BFKeyActionCount; ++i)
			for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
				Keys[i][s] = EKeys::Invalid;
		for (int32 i = 0; i < BFKeyActionCount; ++i)
		{
			const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
			for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
			{
				const FKey Def = BFKeyDefault(Action, s);
				if (Def.IsValid()) Keys[i][s] = Def;
				else break;
			}
		}
	}

	FKey Get(EBFKeyAction Action, int32 Slot) const
	{
		if (!BFKeyActionValid(Action) || Slot < 0 || Slot >= BFMaxBindingsPerAction) return EKeys::Invalid;
		return Keys[static_cast<int32>(Action)][Slot];
	}

	int32 NumBindings(EBFKeyAction Action) const
	{
		if (!BFKeyActionValid(Action)) return 0;
		int32 Count = 0;
		for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
			if (Keys[static_cast<int32>(Action)][s].IsValid()) ++Count;
		return Count;
	}

	bool HasKey(EBFKeyAction Action, const FKey& Key) const
	{
		if (!BFKeyActionValid(Action)) return false;
		for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
			if (Keys[static_cast<int32>(Action)][s] == Key) return true;
		return false;
	}
};

// Haengt eine Belegung an (ohne Toggle, ohne Duplikat), wenn ein Platz frei ist.
inline bool BFAppendKeyBinding(FBFKeyBindingTable& Table, EBFKeyAction Action, const FKey& Key)
{
	if (!BFIsKeyAllowedForAction(Action, Key)) return false;
	if (Table.HasKey(Action, Key)) return false;
	const int32 Index = static_cast<int32>(Action);
	for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
	{
		if (!Table.Keys[Index][s].IsValid())
		{
			Table.Keys[Index][s] = Key;
			return true;
		}
	}
	return false;
}

enum class EBFBindingEditResult : uint8
{
	InvalidKey,
	Added,
	Removed,
	Full
};

// Menue-Bedienung (Mehrfachbelegung): neue Taste/Button/Achse anhaengen; ist
// sie bei derselben Aktion schon belegt, wird sie entfernt. Andere Aktionen
// duerfen dieselbe Taste ebenfalls nutzen (kein Tausch, keine Sperre).
inline EBFBindingEditResult BFToggleKeyBinding(FBFKeyBindingTable& Table, EBFKeyAction Action, const FKey& Key, FString* OutMessage = nullptr)
{
	if (!BFKeyActionValid(Action) || !BFIsKeyAllowedForAction(Action, Key))
	{
		if (OutMessage)
		{
			if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
				*OutMessage = FString(TEXT("Esc (Tastatur) und Start (Controller) bleiben fest für Pause."));
			else if (Action == EBFKeyAction::PadRoll && Key.IsGamepadKey())
				*OutMessage = FString(TEXT("Air-Roll braucht eine Taste (kein Stick)."));
			else if (BFIsGamepadKeyAction(Action))
				*OutMessage = FString(TEXT("Für Controller-Aktionen bitte eine Controller-Taste/Achse verwenden."));
			else if (BFIsSharedKeyAction(Action))
				*OutMessage = FString(TEXT("Diese Eingabe ist nicht zulässig."));
			else
				*OutMessage = FString(TEXT("Hier bitte eine Tastatur- oder Maustaste drücken (Esc bleibt Pause)."));
		}
		return EBFBindingEditResult::InvalidKey;
	}
	const int32 Index = static_cast<int32>(Action);
	if (Table.HasKey(Action, Key))
	{
		// Entfernen und die restlichen Belegungen nach vorn ruecken (Slot 0 bleibt belegt).
		for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
		{
			if (Table.Keys[Index][s] != Key) continue;
			for (int32 k = s; k + 1 < BFMaxBindingsPerAction; ++k) Table.Keys[Index][k] = Table.Keys[Index][k + 1];
			Table.Keys[Index][BFMaxBindingsPerAction - 1] = EKeys::Invalid;
			break;
		}
		if (OutMessage) *OutMessage = FString::Printf(TEXT("%s: %s entfernt"), BFKeyActionLabel(Action), *BFKeyDisplayName(Key));
		return EBFBindingEditResult::Removed;
	}
	if (!BFAppendKeyBinding(Table, Action, Key))
	{
		if (OutMessage) *OutMessage = FString::Printf(TEXT("Maximal %d Belegungen je Aktion – eine vorhandene Eingabe erneut drücken entfernt sie."), BFMaxBindingsPerAction);
		return EBFBindingEditResult::Full;
	}
	FString Others;
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		if (i == Index) continue;
		const EBFKeyAction Other = static_cast<EBFKeyAction>(i);
		if (Table.HasKey(Other, Key))
		{
			if (!Others.IsEmpty()) Others += TEXT(", ");
			Others += BFKeyActionLabel(Other);
		}
	}
	if (OutMessage)
	{
		if (!Others.IsEmpty())
			*OutMessage = FString::Printf(TEXT("%s: %s hinzugefügt (löst auch aus: %s)"), BFKeyActionLabel(Action), *BFKeyDisplayName(Key), *Others);
		else
			*OutMessage = FString::Printf(TEXT("%s: %s hinzugefügt"), BFKeyActionLabel(Action), *BFKeyDisplayName(Key));
	}
	return EBFBindingEditResult::Added;
}

// Einstellungszeile "Key.<Id>=<Name>,<Name>,..." anwenden. Leerer Wert leert
// die Aktion. Rueckgabe true, wenn die Zeile zur Belegung gehoert (auch bei
// ungueltigen Namen -> diese werden uebergangen). Andere Zeilen bleiben unberuehrt.
inline bool BFApplyKeyBindingLine(const FString& Key, const FString& Value, FBFKeyBindingTable& Table)
{
	if (!Key.StartsWith(TEXT("Key."), ESearchCase::CaseSensitive)) return false;
	const FString Id = Key.Mid(4);
	EBFKeyAction Action;
	if (!BFKeyActionFromId(Id, Action)) return false;
	const int32 Index = static_cast<int32>(Action);
	// Alte Ids RollLeft/RollRight nur ergaenzen (Standard-Gamepadbelegung LB/RB
	// bleibt erhalten), sonst die Aktion neu aufbauen.
	const bool bLegacyAlias = Id.Equals(TEXT("RollLeft"), ESearchCase::IgnoreCase) || Id.Equals(TEXT("RollRight"), ESearchCase::IgnoreCase);
	// Werte sammeln: leerer Wert leert die Aktion; ein nicht leerer Wert ohne
	// gueltige Eingabe laesst die Aktion unveraendert (Schutz vor Tippfehlern).
	TArray<FKey> Parsed;
	TArray<FString> Tokens;
	Value.ParseIntoArray(Tokens, TEXT(","), false);
	for (FString Token : Tokens)
	{
		Token = Token.TrimStartAndEnd();
		FKey NewKey;
		if (BFKeyNameToKey(Token, NewKey) && BFIsKeyAllowedForAction(Action, NewKey)) Parsed.Add(NewKey);
	}
	if (!bLegacyAlias)
	{
		if (!Parsed.IsEmpty() || Value.TrimStartAndEnd().IsEmpty())
		{
			for (int32 s = 0; s < BFMaxBindingsPerAction; ++s) Table.Keys[Index][s] = EKeys::Invalid;
		}
	}
	for (const FKey& NewKey : Parsed) BFAppendKeyBinding(Table, Action, NewKey);
	return true;
}

// Alle Zeilen der Belegung fuer die Einstellungsdatei.
inline FString BFSerializeKeyBindings(const FBFKeyBindingTable& Table)
{
	FString Out;
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
		FString List;
		for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
		{
			const FKey K = Table.Get(Action, s);
			if (!K.IsValid()) continue;
			if (!List.IsEmpty()) List += TEXT(",");
			List += K.GetFName().ToString();
		}
		Out += FString::Printf(TEXT("Key.%s=%s\n"), BFKeyActionId(Action), *List);
	}
	return Out;
}
