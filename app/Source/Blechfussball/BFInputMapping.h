#pragma once
#include "CoreMinimal.h"
#include "BFSim.h"
#include "BFKeyBindings.h"
#include "Templates/Function.h"

// P10e (Nachbesserung P9-Fahrtest): Weltfreie Eingabe-Zuordnung.
//
// ABFPlayerController::PollInput tastet Tastatur- und Gamepad-Zustand
// direkt ab (keine BindAxis-/Enhanced-Input-Bindings noetig) und
// uebergibt die Rohwerte hierher. Diese Logik ist bewusst ohne Welt,
// Controller oder Engine-Eingabe testbar (Automation:
// Blechfussball.Input.GamepadMapping).
//
// Belegung Gamepad:
//   Gamepad_LeftX          -> Steer und Yaw (rechts = +1)
//   Gamepad_LeftY          -> Pitch (Stick hoch = +1, wie W)
//   Gamepad_RightX         -> Roll und AirRoll (nur BFBuildInput; im Spiel
//                             schwenkt der rechte Stick seit P16 die Kamera)
//   Gamepad_RightTrigger   -> Throttle +1
//   Gamepad_LeftTrigger    -> Throttle -1 (Bremsen/Rueckwaerts)
//   Gamepad_FaceButton_Bottom -> Jump
//   Gamepad_FaceButton_Right  -> Boost
//   Gamepad_FaceButton_Left   -> Drift
//
// Vorrang: Ist die zugehoerige Tastaturtaste gedrueckt (Wert != 0),
// gewinnt sie ueber der Gamepad-Achse (verhindert, dass ein leicht
// driftender Stick die Tastatur ueberschreibt). Buttons sind ODER
// aus Tastatur und Gamepad.
//
// Deadzone 0.25 (wie AxisConfig in Config\DefaultInput.ini): Rohwerte
// werden hier rescalend behandelt (unter/einschliesslich Deadzone -> 0,
// darueber (|v|-dz)/(1-dz) mit Vorzeichen), nicht nur geklemmt. Der
// Controller speist bewusst die Rohwerte (PlayerInput->GetRawKeyValue)
// ein, damit die Deadzone genau einmal und testbar angewendet wird.

inline constexpr float BFGamepadDeadZone = 0.25f;

// Analogachse mit Deadzone rescalen und auf -1..1 klemmen.
// NaN -> 0. Werte mit |v| <= DeadZone werden zu 0.
inline float BFApplyGamepadDeadZone(float Value, float DeadZone = BFGamepadDeadZone)
{
	if (FMath::IsNaN(Value)) return 0.f;
	DeadZone = FMath::Clamp(DeadZone, 0.f, 0.999f);
	const float AbsValue = FMath::Abs(Value);
	if (AbsValue <= DeadZone) return 0.f;
	const float Rescaled = (AbsValue - DeadZone) / (1.f - DeadZone);
	return FMath::Clamp(Value < 0.f ? -Rescaled : Rescaled, -1.f, 1.f);
}

// Trigger-Differenz: RightTrigger (+1) minus LeftTrigger (-1), geklemmt.
// Trigger-Eingaben liegen in 0..1 (digital 0/1 bzw. analog).
inline float BFGamepadThrottle(float RightTrigger, float LeftTrigger)
{
	return FMath::Clamp(FMath::Clamp(RightTrigger, 0.f, 1.f) - FMath::Clamp(LeftTrigger, 0.f, 1.f), -1.f, 1.f);
}

// Tastatur hat Vorrang, sobald sie einen Wert != 0 liefert.
inline float BFKeyboardOrGamepad(float KeyboardValue, float GamepadValue)
{
	return KeyboardValue != 0.f ? FMath::Clamp(KeyboardValue, -1.f, 1.f) : FMath::Clamp(GamepadValue, -1.f, 1.f);
}

// Tastatur-Zustand (diskret, jeweils -1..1 bzw. bool), wie von
// IsInputKeyDown in PollInput gebildet.
struct FBFKeyboardAxes
{
	float Throttle = 0.f;
	float Steer = 0.f;
	float Pitch = 0.f;
	float Yaw = 0.f;
	float Roll = 0.f;
	float AirRoll = 0.f;
	bool bJump = false;
	bool bBoost = false;
	bool bDrift = false;
};

// Gamepad-Rohwerte (unverarbeitet, vor Deadzone). Trigger 0..1.
struct FBFGamepadAxes
{
	float LeftX = 0.f;
	float LeftY = 0.f;
	float RightX = 0.f;
	float RightTrigger = 0.f;
	float LeftTrigger = 0.f;
	bool bJump = false;
	bool bBoost = false;
	bool bDrift = false;
};

// Baut den FBFInput aus Tastatur- und Gamepad-Zustand (siehe oben).
inline FBFInput BFBuildInput(const FBFKeyboardAxes& Keyboard, const FBFGamepadAxes& Gamepad)
{
	const float PadSteer = BFApplyGamepadDeadZone(Gamepad.LeftX);
	const float PadPitch = BFApplyGamepadDeadZone(Gamepad.LeftY);
	const float PadRoll = BFApplyGamepadDeadZone(Gamepad.RightX);
	FBFInput In;
	In.Throttle = BFKeyboardOrGamepad(Keyboard.Throttle, BFGamepadThrottle(Gamepad.RightTrigger, Gamepad.LeftTrigger));
	In.Steer = BFKeyboardOrGamepad(Keyboard.Steer, PadSteer);
	In.Yaw = BFKeyboardOrGamepad(Keyboard.Yaw, PadSteer);
	In.Pitch = BFKeyboardOrGamepad(Keyboard.Pitch, PadPitch);
	In.Roll = BFKeyboardOrGamepad(Keyboard.Roll, PadRoll);
	In.AirRoll = BFKeyboardOrGamepad(Keyboard.AirRoll, PadRoll);
	In.Jump = Keyboard.bJump || Gamepad.bJump;
	In.Boost = Keyboard.bBoost || Gamepad.bBoost;
	In.Drift = Keyboard.bDrift || Gamepad.bDrift;
	return In;
}

// Tastenbelegung (28.12.2026, Mehrfachbelegung): ist irgendeine Tastaturtaste
// der Aktion gedrueckt? KbDown kapselt die Engine-Abfrage (IsInputKeyDown).
inline bool BFIsKeyboardActionDown(const FBFKeyBindingTable& Keys, EBFKeyAction Action, TFunctionRef<bool(const FKey&)> KbDown)
{
	for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
	{
		const FKey K = Keys.Get(Action, s);
		if (!K.IsValid() || K.IsGamepadKey()) continue;
		if (KbDown(K)) return true;
	}
	return false;
}

// Ist irgendeine Gamepad-Taste/Achse der Aktion ausgelenkt/gedrueckt?
// PadRaw liefert den Rohwert (PlayerInput->GetRawKeyValue: Button 0/1,
// Stick -1..1, Trigger 0..1).
inline bool BFIsGamepadActionDown(const FBFKeyBindingTable& Keys, EBFKeyAction Action, TFunctionRef<float(const FKey&)> PadRaw, float Threshold = 0.5f)
{
	for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
	{
		const FKey K = Keys.Get(Action, s);
		if (!K.IsValid() || !K.IsGamepadKey()) continue;
		if (FMath::Abs(PadRaw(K)) > Threshold) return true;
	}
	return false;
}

// Baut den FBFInput aus der konfigurierbaren Belegung (Tastatur + Controller).
// Zuordnung wie bisher, zusaetzlich:
//   - Air-Roll-Taste (PadRoll) gehalten: linker Stick X rollt statt zu gieren.
//   - Controller-Achsen (Gas/Bremse/Lenken/Nicken) kommen aus der
//     Tabelle; Sticks mit Deadzone 0.25 und Rescale, Trigger 0..1, Buttons 0/1.
//   - Freeroll links/rechts (Tastatur Q/E, Controller LB/RB, umbelegbar) rollt
//     um die Laengsachse und addiert sich zum Air-Roll.
//   - Mehrfachbelegung: alle Belegungen einer Aktion sind ODER-verknuepft;
//     dieselbe Taste darf mehrere Aktionen ausloesen.
//   - Tastatur-Vorrang bleibt: eine gedrueckte Tastaturtaste schlaegt die
//     zugehoerige Gamepad-Achse (BFKeyboardOrGamepad).
// KbDown und PadRaw kapseln die Engine-Abfragen, damit die Logik ohne Welt
// und ohne Hardware testbar bleibt.
inline FBFInput BFBuildBoundInput(const FBFKeyBindingTable& Keys,
	TFunctionRef<bool(const FKey&)> KbDown,
	TFunctionRef<float(const FKey&)> PadRaw)
{
	auto KbAction = [&Keys, &KbDown](EBFKeyAction A) { return BFIsKeyboardActionDown(Keys, A, KbDown); };
	auto KbAxis = [&KbAction](EBFKeyAction Positive, EBFKeyAction Negative) -> float
	{
		return (KbAction(Positive) ? 1.f : 0.f) - (KbAction(Negative) ? 1.f : 0.f);
	};
	auto PadAction = [&Keys, &PadRaw](EBFKeyAction A) { return BFIsGamepadActionDown(Keys, A, PadRaw); };
	auto PadAxis = [&Keys, &PadRaw](EBFKeyAction Action, bool bDeadZone, bool bUnipolar) -> float
	{
		float Sum = 0.f;
		for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
		{
			const FKey K = Keys.Get(Action, s);
			if (!K.IsValid() || !K.IsGamepadKey()) continue;
			const float Raw = PadRaw(K);
			if (bDeadZone) Sum += BFApplyGamepadDeadZone(Raw);
			else if (bUnipolar) Sum += FMath::Clamp(Raw, 0.f, 1.f);
			else Sum += FMath::Clamp(Raw, -1.f, 1.f);
		}
		return bUnipolar ? FMath::Clamp(Sum, 0.f, 1.f) : FMath::Clamp(Sum, -1.f, 1.f);
	};

	const float KbThrottle = KbAxis(EBFKeyAction::Forward, EBFKeyAction::Backward);
	const float KbSteer = KbAxis(EBFKeyAction::SteerRight, EBFKeyAction::SteerLeft);
	const float KbRoll = KbAxis(EBFKeyAction::FreeRollRight, EBFKeyAction::FreeRollLeft);
	const float PadThrottle = PadAxis(EBFKeyAction::PadThrottle, false, true) - PadAxis(EBFKeyAction::PadBrake, false, true);
	const float PadSteer = PadAxis(EBFKeyAction::PadSteer, true, false);
	const float PadPitch = PadAxis(EBFKeyAction::PadPitch, true, false);
	const bool bAirRoll = PadAction(EBFKeyAction::PadRoll);
	const float PadYaw = bAirRoll ? 0.f : PadSteer;
	const float PadRoll = bAirRoll ? PadSteer : 0.f;
	const float PadFreeRoll = (PadAction(EBFKeyAction::FreeRollRight) ? 1.f : 0.f) - (PadAction(EBFKeyAction::FreeRollLeft) ? 1.f : 0.f);

	FBFInput In;
	In.Throttle = BFKeyboardOrGamepad(KbThrottle, PadThrottle);
	In.Steer = BFKeyboardOrGamepad(KbSteer, PadSteer);
	In.Pitch = BFKeyboardOrGamepad(KbThrottle, PadPitch);
	In.Yaw = BFKeyboardOrGamepad(KbSteer, PadYaw);
	In.Roll = BFKeyboardOrGamepad(KbRoll, FMath::Clamp(PadRoll + PadFreeRoll, -1.f, 1.f));
	In.AirRoll = In.Roll;
	In.Jump = KbAction(EBFKeyAction::Jump) || PadAction(EBFKeyAction::PadJump);
	In.Boost = KbAction(EBFKeyAction::Boost) || PadAction(EBFKeyAction::PadBoost);
	In.Drift = KbAction(EBFKeyAction::Drift) || PadAction(EBFKeyAction::PadDrift);
	return In;
}
