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
//   Gamepad_RightX         -> Roll und AirRoll (rechts = +1)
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

// Tastenbelegung (Nutzerauftrag 28.12.2026): bildet den Tastatur-Zustand aus
// der konfigurierbaren Tabelle (BFKeyBindings.h). Die Zuordnung der Tasten zu
// den Achsen/Buttons ist dieselbe wie zuvor bei fester Belegung:
//   Vorwaerts/Rueckwaerts -> Throttle (+1/-1) und Pitch (wie W/S)
//   Rechts/Links         -> Steer (+1/-1) und Yaw
//   Roll rechts/links    -> Roll (+1/-1) und AirRoll
//   Springen/Boost/Drift -> Jump/Boost/Drift
// IsDown kapselt die Engine-Abfrage (PollInput: IsInputKeyDown), damit die
// Logik ohne Welt/Controller testbar bleibt.
inline FBFKeyboardAxes BFBuildKeyboardAxes(const FBFKeyBindingTable& Keys, TFunctionRef<bool(const FKey&)> IsDown)
{
	auto Down = [&IsDown, &Keys](EBFKeyAction Action) -> float
	{
		return IsDown(Keys.Get(Action)) ? 1.f : 0.f;
	};
	FBFKeyboardAxes Keyboard;
	Keyboard.Throttle = Down(EBFKeyAction::Forward) - Down(EBFKeyAction::Backward);
	Keyboard.Steer = Down(EBFKeyAction::SteerRight) - Down(EBFKeyAction::SteerLeft);
	Keyboard.Pitch = Keyboard.Throttle;
	Keyboard.Yaw = Keyboard.Steer;
	Keyboard.Roll = Down(EBFKeyAction::RollRight) - Down(EBFKeyAction::RollLeft);
	Keyboard.AirRoll = Keyboard.Roll;
	Keyboard.bJump = IsDown(Keys.Get(EBFKeyAction::Jump));
	Keyboard.bBoost = IsDown(Keys.Get(EBFKeyAction::Boost));
	Keyboard.bDrift = IsDown(Keys.Get(EBFKeyAction::Drift));
	return Keyboard;
}
