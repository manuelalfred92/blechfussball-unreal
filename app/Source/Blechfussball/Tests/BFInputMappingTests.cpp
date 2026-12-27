// P10e - Gamepad-Zuordnung (BFInputMapping, weltfrei/deterministisch).
// Deckt Deadzone, Tastatur-Vorrang, Achsenzuordnung, Trigger und
// Vorzeichen ab. Kein Hardware-Gamepad noetig (nur reine Funktionen).
#include "../BFInputMapping.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputGamepadMapping, TEXT("Blechfussball.Input.GamepadMapping"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFInputGamepadMapping::RunTest(const FString& Parameters)
{
	// Deadzone: unter/einschliesslich 0.25 -> 0, darueber rescalen.
	TestTrue(TEXT("Deadzone 0.24 -> 0"), BFApplyGamepadDeadZone(0.24f) == 0.f);
	TestTrue(TEXT("Deadzone -0.24 -> 0"), BFApplyGamepadDeadZone(-0.24f) == 0.f);
	TestTrue(TEXT("Deadzone-Grenze 0.25 -> 0"), BFApplyGamepadDeadZone(0.25f) == 0.f);
	TestTrue(TEXT("Deadzone 0.625 -> 0.5 (rescalend)"), FMath::IsNearlyEqual(BFApplyGamepadDeadZone(0.625f), 0.5f, 1e-6f));
	TestTrue(TEXT("Deadzone -0.625 -> -0.5 (rescalend)"), FMath::IsNearlyEqual(BFApplyGamepadDeadZone(-0.625f), -0.5f, 1e-6f));
	TestTrue(TEXT("Volle Achse 1.0 -> 1.0"), FMath::IsNearlyEqual(BFApplyGamepadDeadZone(1.f), 1.f, 1e-6f));
	TestTrue(TEXT("Achse ueber 1 geklemmt"), BFApplyGamepadDeadZone(1.2f) == 1.f && BFApplyGamepadDeadZone(-1.2f) == -1.f);
	TestTrue(TEXT("NaN -> 0"), BFApplyGamepadDeadZone(NAN) == 0.f);

	// Trigger: Right +1, Left -1, Differenz geklemmt.
	TestTrue(TEXT("RightTrigger 1 -> Throttle 1"), BFGamepadThrottle(1.f, 0.f) == 1.f);
	TestTrue(TEXT("LeftTrigger 1 -> Throttle -1"), BFGamepadThrottle(0.f, 1.f) == -1.f);
	TestTrue(TEXT("Beide Trigger 1 -> Throttle 0"), BFGamepadThrottle(1.f, 1.f) == 0.f);
	TestTrue(TEXT("Trigger-Differenz analog"), FMath::IsNearlyEqual(BFGamepadThrottle(0.5f, 0.25f), 0.25f, 1e-6f));

	// Achsenzuordnung und Vorzeichen (nur Gamepad).
	{
		FBFGamepadAxes Gamepad;
		Gamepad.LeftX = 1.f;
		Gamepad.LeftY = 1.f;
		Gamepad.RightX = 1.f;
		FBFInput In = BFBuildInput(FBFKeyboardAxes(), Gamepad);
		TestTrue(TEXT("LeftX rechts -> Steer +1"), In.Steer == 1.f);
		TestTrue(TEXT("LeftX rechts -> Yaw +1"), In.Yaw == 1.f);
		TestTrue(TEXT("LeftY hoch -> Pitch +1 (wie W)"), In.Pitch == 1.f);
		TestTrue(TEXT("RightX rechts -> Roll +1"), In.Roll == 1.f);
		TestTrue(TEXT("RightX rechts -> AirRoll +1"), In.AirRoll == 1.f);
	}
	{
		FBFGamepadAxes Gamepad;
		Gamepad.LeftX = -1.f;
		Gamepad.LeftY = -1.f;
		Gamepad.RightX = -1.f;
		FBFInput In = BFBuildInput(FBFKeyboardAxes(), Gamepad);
		TestTrue(TEXT("LeftX links -> Steer -1"), In.Steer == -1.f);
		TestTrue(TEXT("LeftX links -> Yaw -1"), In.Yaw == -1.f);
		TestTrue(TEXT("LeftY runter -> Pitch -1"), In.Pitch == -1.f);
		TestTrue(TEXT("RightX links -> Roll -1"), In.Roll == -1.f);
		TestTrue(TEXT("RightX links -> AirRoll -1"), In.AirRoll == -1.f);
	}
	{
		FBFGamepadAxes Gamepad;
		Gamepad.RightTrigger = 1.f;
		TestTrue(TEXT("RightTrigger -> Throttle +1"), BFBuildInput(FBFKeyboardAxes(), Gamepad).Throttle == 1.f);
		Gamepad.RightTrigger = 0.f;
		Gamepad.LeftTrigger = 1.f;
		TestTrue(TEXT("LeftTrigger -> Throttle -1"), BFBuildInput(FBFKeyboardAxes(), Gamepad).Throttle == -1.f);
	}
	// Kleine, unter der Deadzone liegende Stick-Auslenkung: alles 0.
	{
		FBFGamepadAxes Gamepad;
		Gamepad.LeftX = 0.2f; Gamepad.LeftY = -0.2f; Gamepad.RightX = 0.2f;
		FBFInput In = BFBuildInput(FBFKeyboardAxes(), Gamepad);
		TestTrue(TEXT("Stick unter Deadzone -> Achsen 0"), In.Steer == 0.f && In.Yaw == 0.f && In.Pitch == 0.f && In.Roll == 0.f && In.AirRoll == 0.f);
	}

	// Tastatur-Vorrang: gedrueckte Taste schlaegt driftenden Stick.
	{
		FBFKeyboardAxes Keyboard;
		Keyboard.Steer = 1.f; Keyboard.Yaw = 1.f; Keyboard.Throttle = 1.f; Keyboard.Pitch = 1.f;
		FBFGamepadAxes Gamepad;
		Gamepad.LeftX = -1.f; Gamepad.LeftY = -1.f; Gamepad.LeftTrigger = 1.f;
		FBFInput In = BFBuildInput(Keyboard, Gamepad);
		TestTrue(TEXT("Tastatur Steer/Yaw schlaegt LeftX"), In.Steer == 1.f && In.Yaw == 1.f);
		TestTrue(TEXT("Tastatur Throttle/Pitch schlaegt Trigger/LeftY"), In.Throttle == 1.f && In.Pitch == 1.f);
	}
	{
		// Ohne Tastatur gilt der Gamepad-Wert (inkl. Deadzone-Rescale).
		FBFGamepadAxes Gamepad;
		Gamepad.LeftX = 0.625f;
		FBFInput In = BFBuildInput(FBFKeyboardAxes(), Gamepad);
		TestTrue(TEXT("Gamepad ohne Tastatur: 0.625 -> Steer/Yaw 0.5"), FMath::IsNearlyEqual(In.Steer, 0.5f, 1e-6f) && FMath::IsNearlyEqual(In.Yaw, 0.5f, 1e-6f));
	}

	// Buttons: ODER aus Tastatur und Gamepad.
	{
		FBFGamepadAxes Gamepad;
		Gamepad.bJump = true; Gamepad.bBoost = true; Gamepad.bDrift = true;
		FBFInput In = BFBuildInput(FBFKeyboardAxes(), Gamepad);
		TestTrue(TEXT("Gamepad-Buttons -> Jump/Boost/Drift"), In.Jump && In.Boost && In.Drift);
		FBFKeyboardAxes Keyboard;
		Keyboard.bJump = true; Keyboard.bBoost = true; Keyboard.bDrift = true;
		FBFInput KbIn = BFBuildInput(Keyboard, FBFGamepadAxes());
		TestTrue(TEXT("Tastatur-Buttons -> Jump/Boost/Drift"), KbIn.Jump && KbIn.Boost && KbIn.Drift);
		TestTrue(TEXT("Keine Buttons -> alle false"), !BFBuildInput(FBFKeyboardAxes(), FBFGamepadAxes()).Jump
			&& !BFBuildInput(FBFKeyboardAxes(), FBFGamepadAxes()).Boost
			&& !BFBuildInput(FBFKeyboardAxes(), FBFGamepadAxes()).Drift);
	}
	return true;
}
