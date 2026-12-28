#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

// Tastatur-Tastenbelegung (Nutzerauftrag 28.12.2026: im Menue und im
// Pausenmenue aenderbar). Bewusst weltfrei und deterministisch testbar
// (Automation: Blechfussball.Input.KeyBindings) - dieselbe Linie wie
// BFInputMapping.h. Die Gamepad-Belegung bleibt fest (BFInputMapping.h).
//
// Regeln:
// - Eine Taste je Aktion; Standard ist die bisherige Belegung (W/S, A/D,
//   Leertaste, Shift links, Strg links, Q/E, C, Tab, R, T).
// - Esc bleibt fest fuer Pause (nicht umbelegbar).
// - Nur Tastaturtasten (Kategorie "Key"), keine Gamepad-/Maus-/Achstasten.
// - Ist die neue Taste bereits einer anderen Aktion zugeordnet, werden
//   beide Aktionen getauscht (so bleiben alle Tasten eindeutig).
// - Gespeichert wird je Aktion eine Zeile "Key.<Id>=<FKey-Name>" in
//   blechfussball_settings.txt (BFSettings.cpp).

enum class EBFKeyAction : uint8
{
	Forward = 0,   // W  Gas
	Backward,      // S  Bremse / Rueckwaerts
	SteerLeft,     // A  Lenken links
	SteerRight,    // D  Lenken rechts
	Jump,          // Leertaste
	Boost,         // Shift links
	Drift,         // Strg links
	RollLeft,      // Q  Air-Roll links
	RollRight,     // E  Air-Roll rechts
	BallCam,       // C  Ballkamera
	Scoreboard,    // Tab Spielerliste
	ResetBall,     // R  Ball zuruecksetzen (Training)
	ResetCar,      // T  Auto zuruecksetzen (Training)
	Count
};

inline constexpr int32 BFKeyActionCount = static_cast<int32>(EBFKeyAction::Count);

inline bool BFKeyActionValid(EBFKeyAction Action)
{
	const int32 Index = static_cast<int32>(Action);
	return Index >= 0 && Index < BFKeyActionCount;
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
	case EBFKeyAction::RollLeft: return TEXT("RollLeft");
	case EBFKeyAction::RollRight: return TEXT("RollRight");
	case EBFKeyAction::BallCam: return TEXT("BallCam");
	case EBFKeyAction::Scoreboard: return TEXT("Scoreboard");
	case EBFKeyAction::ResetBall: return TEXT("ResetBall");
	case EBFKeyAction::ResetCar: return TEXT("ResetCar");
	default: return TEXT("");
	}
}

inline bool BFKeyActionFromId(const FString& Id, EBFKeyAction& OutAction)
{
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
	case EBFKeyAction::RollLeft: return TEXT("Air-Roll links");
	case EBFKeyAction::RollRight: return TEXT("Air-Roll rechts");
	case EBFKeyAction::BallCam: return TEXT("Ballkamera");
	case EBFKeyAction::Scoreboard: return TEXT("Spielerliste");
	case EBFKeyAction::ResetBall: return TEXT("Ball zurücksetzen");
	case EBFKeyAction::ResetCar: return TEXT("Auto zurücksetzen");
	default: return TEXT("");
	}
}

// Standardtaste (bisherige feste Belegung).
inline FKey BFKeyDefault(EBFKeyAction Action)
{
	switch (Action)
	{
	case EBFKeyAction::Forward: return EKeys::W;
	case EBFKeyAction::Backward: return EKeys::S;
	case EBFKeyAction::SteerLeft: return EKeys::A;
	case EBFKeyAction::SteerRight: return EKeys::D;
	case EBFKeyAction::Jump: return EKeys::SpaceBar;
	case EBFKeyAction::Boost: return EKeys::LeftShift;
	case EBFKeyAction::Drift: return EKeys::LeftControl;
	case EBFKeyAction::RollLeft: return EKeys::Q;
	case EBFKeyAction::RollRight: return EKeys::E;
	case EBFKeyAction::BallCam: return EKeys::C;
	case EBFKeyAction::Scoreboard: return EKeys::Tab;
	case EBFKeyAction::ResetBall: return EKeys::R;
	case EBFKeyAction::ResetCar: return EKeys::T;
	default: return EKeys::Invalid;
	}
}

// Darf diese Taste einer Aktion zugewiesen werden? Nur gueltige
// Tastaturtasten; Esc bleibt Pause.
inline bool BFIsRebindableKey(const FKey& Key)
{
	if (!Key.IsValid()) return false;
	if (Key == EKeys::Escape) return false;
	if (!Key.IsBindableToActions()) return false;
	return Key.GetMenuCategory() == EKeys::NAME_KeyboardCategory;
}

// Lesbarer Tastaturname (deutsch fuer Sondertasten, sonst Engine-Kurzname).
inline FString BFKeyDisplayName(const FKey& Key)
{
	if (!Key.IsValid()) return TEXT("?");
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
	return Key.GetDisplayName(false).ToString();
}

// FKey-Name aus der Einstellungsdatei -> Taste (nur zulaessige Tasten).
inline bool BFKeyNameToKey(const FString& Name, FKey& OutKey)
{
	if (Name.IsEmpty()) return false;
	const FName KeyName(*Name);
	const FKey Key(KeyName);
	if (!BFIsRebindableKey(Key)) return false;
	OutKey = Key;
	return true;
}

struct FBFKeyBindingTable
{
	FKey Keys[BFKeyActionCount];

	FBFKeyBindingTable() { ResetDefaults(); }

	void ResetDefaults()
	{
		for (int32 i = 0; i < BFKeyActionCount; ++i)
			Keys[i] = BFKeyDefault(static_cast<EBFKeyAction>(i));
	}

	FKey Get(EBFKeyAction Action) const
	{
		return BFKeyActionValid(Action) ? Keys[static_cast<int32>(Action)] : EKeys::Invalid;
	}
};

// Setzt eine Taste. Ist sie bereits einer anderen Aktion zugeordnet, werden
// beide Aktionen getauscht (bleibt eindeutig). Rueckgabe false = Taste nicht
// zulaessig, Tabelle unveraendert; OutMessage traegt dann den Hinweistext.
inline bool BFSetKeyBinding(FBFKeyBindingTable& Table, EBFKeyAction Action, const FKey& NewKey, FString* OutMessage = nullptr)
{
	if (!BFKeyActionValid(Action)) return false;
	if (!BFIsRebindableKey(NewKey))
	{
		if (OutMessage)
		{
			*OutMessage = (NewKey == EKeys::Escape)
				? FString(TEXT("Esc bleibt fest für Pause und kann nicht belegt werden."))
				: FString(TEXT("Diese Taste ist nicht zulässig – bitte eine Tastaturtaste drücken."));
		}
		return false;
	}
	const int32 Index = static_cast<int32>(Action);
	const FKey OldKey = Table.Keys[Index];
	if (OldKey == NewKey)
	{
		if (OutMessage) *OutMessage = FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *BFKeyDisplayName(NewKey));
		return true;
	}
	int32 OtherIndex = -1;
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		if (i != Index && Table.Keys[i] == NewKey) { OtherIndex = i; break; }
	}
	if (OtherIndex >= 0)
	{
		Table.Keys[OtherIndex] = OldKey;
		Table.Keys[Index] = NewKey;
		if (OutMessage)
		{
			*OutMessage = FString::Printf(TEXT("%s: %s (getauscht mit %s)"),
				BFKeyActionLabel(Action), *BFKeyDisplayName(NewKey), BFKeyActionLabel(static_cast<EBFKeyAction>(OtherIndex)));
		}
		return true;
	}
	Table.Keys[Index] = NewKey;
	if (OutMessage) *OutMessage = FString::Printf(TEXT("%s: %s"), BFKeyActionLabel(Action), *BFKeyDisplayName(NewKey));
	return true;
}

// Einstellungszeile "Key.<Id>=<FKey-Name>" anwenden. Rueckgabe true, wenn die
// Zeile zur Tastenbelegung gehoert (auch bei ungueltigem Wert -> Standard
// bleibt). Andere Zeilen bleiben unberuehrt.
inline bool BFApplyKeyBindingLine(const FString& Key, const FString& Value, FBFKeyBindingTable& Table)
{
	if (!Key.StartsWith(TEXT("Key."), ESearchCase::CaseSensitive)) return false;
	EBFKeyAction Action;
	if (!BFKeyActionFromId(Key.Mid(4), Action)) return false;
	FKey NewKey;
	if (BFKeyNameToKey(Value, NewKey)) BFSetKeyBinding(Table, Action, NewKey);
	return true;
}

// Alle Zeilen der Tastenbelegung fuer die Einstellungsdatei.
inline FString BFSerializeKeyBindings(const FBFKeyBindingTable& Table)
{
	FString Out;
	for (int32 i = 0; i < BFKeyActionCount; ++i)
	{
		const EBFKeyAction Action = static_cast<EBFKeyAction>(i);
		Out += FString::Printf(TEXT("Key.%s=%s\n"), BFKeyActionId(Action), *Table.Get(Action).GetFName().ToString());
	}
	return Out;
}
