// Tasten-/Controllerbelegung - weltfrei/deterministisch (BFKeyBindings.h,
// BFBuildBoundInput in BFInputMapping.h). Deckt Standardbelegung (Tastatur +
// Controller), Freeroll, Mehrfachbelegung (mehrere Eingaben je Aktion),
// Doppelbelegung ueber Aktionen (keine Tausch-Regel), Umbelegung von Buttons
// und Achsen, Ablehnung reservierter/falscher Geraete, Reset sowie das
// Einstellungs-Zeilenformat ab. Keine Welt, keine Datei, keine Hardware.
#include "../BFInputMapping.h"
#include "../BFKeyBindings.h"
#include "Misc/AutomationTest.h"

static bool BFTestSameTable(const FBFKeyBindingTable& A, const FBFKeyBindingTable& B)
{
	for (int32 i = 0; i < BFKeyActionCount; ++i)
		for (int32 s = 0; s < BFMaxBindingsPerAction; ++s)
			if (A.Keys[i][s] != B.Keys[i][s]) return false;
	return true;
}

struct FBFTestInputs
{
	TSet<FKey> KbDown;
	TMap<FKey, float> PadRaw;

	FBFInput Build(const FBFKeyBindingTable& T) const
	{
		return BFBuildBoundInput(T,
			[this](const FKey& K) { return KbDown.Contains(K); },
			[this](const FKey& K) { return PadRaw.Contains(K) ? PadRaw[K] : 0.f; });
	}
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFKeyBindingsTest, TEXT("Blechfussball.Input.KeyBindings"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFKeyBindingsTest::RunTest(const FString& Parameters)
{
	// Standardbelegung Tastatur + Controller + Freeroll.
	{
		const FBFKeyBindingTable T;
		TestTrue(TEXT("Default Forward=W"), T.Get(EBFKeyAction::Forward, 0) == EKeys::W);
		TestTrue(TEXT("Default Backward=S"), T.Get(EBFKeyAction::Backward, 0) == EKeys::S);
		TestTrue(TEXT("Default SteerLeft=A"), T.Get(EBFKeyAction::SteerLeft, 0) == EKeys::A);
		TestTrue(TEXT("Default SteerRight=D"), T.Get(EBFKeyAction::SteerRight, 0) == EKeys::D);
		TestTrue(TEXT("Default Jump=SpaceBar"), T.Get(EBFKeyAction::Jump, 0) == EKeys::SpaceBar);
		TestTrue(TEXT("Default Boost=LeftShift"), T.Get(EBFKeyAction::Boost, 0) == EKeys::LeftShift);
		TestTrue(TEXT("Default Drift=LeftControl"), T.Get(EBFKeyAction::Drift, 0) == EKeys::LeftControl);
		TestTrue(TEXT("Default BallCam=C"), T.Get(EBFKeyAction::BallCam, 0) == EKeys::C);
		TestTrue(TEXT("Default Scoreboard=Tab"), T.Get(EBFKeyAction::Scoreboard, 0) == EKeys::Tab);
		TestTrue(TEXT("Default ResetBall=R"), T.Get(EBFKeyAction::ResetBall, 0) == EKeys::R);
		TestTrue(TEXT("Default ResetCar=T"), T.Get(EBFKeyAction::ResetCar, 0) == EKeys::T);
		TestTrue(TEXT("Default Freeroll links = Q + LB"), T.Get(EBFKeyAction::FreeRollLeft, 0) == EKeys::Q && T.Get(EBFKeyAction::FreeRollLeft, 1) == EKeys::Gamepad_LeftShoulder && T.NumBindings(EBFKeyAction::FreeRollLeft) == 2);
		TestTrue(TEXT("Default Freeroll rechts = E + RB"), T.Get(EBFKeyAction::FreeRollRight, 0) == EKeys::E && T.Get(EBFKeyAction::FreeRollRight, 1) == EKeys::Gamepad_RightShoulder && T.NumBindings(EBFKeyAction::FreeRollRight) == 2);
		TestTrue(TEXT("Default PadThrottle=RightTrigger"), T.Get(EBFKeyAction::PadThrottle, 0) == EKeys::Gamepad_RightTrigger);
		TestTrue(TEXT("Default PadBrake=LeftTrigger"), T.Get(EBFKeyAction::PadBrake, 0) == EKeys::Gamepad_LeftTrigger);
		TestTrue(TEXT("Default PadSteer=LeftX"), T.Get(EBFKeyAction::PadSteer, 0) == EKeys::Gamepad_LeftX);
		TestTrue(TEXT("Default PadPitch=LeftY"), T.Get(EBFKeyAction::PadPitch, 0) == EKeys::Gamepad_LeftY);
		TestTrue(TEXT("Default Air-Roll=X (P16)"), T.Get(EBFKeyAction::PadRoll, 0) == EKeys::Gamepad_FaceButton_Left);
		TestTrue(TEXT("Default PadJump=A"), T.Get(EBFKeyAction::PadJump, 0) == EKeys::Gamepad_FaceButton_Bottom);
		TestTrue(TEXT("Default PadBoost=B"), T.Get(EBFKeyAction::PadBoost, 0) == EKeys::Gamepad_FaceButton_Right);
		TestTrue(TEXT("Default PadDrift=X"), T.Get(EBFKeyAction::PadDrift, 0) == EKeys::Gamepad_FaceButton_Left);
		TestTrue(TEXT("Default PadBallCam=Y"), T.Get(EBFKeyAction::PadBallCam, 0) == EKeys::Gamepad_FaceButton_Top);
		TestTrue(TEXT("22 Aktionen"), BFKeyActionCount == 22);
		for (int32 i = 0; i < BFKeyActionCount; ++i)
		{
			const EBFKeyAction A = static_cast<EBFKeyAction>(i);
			TestTrue(TEXT("jede Aktion hat Standardbelegung"), T.NumBindings(A) >= 1);
		}
	}

	// Tastatur-Achsen/Buttons mit Standardbelegung (Vorzeichen wie bisher).
	{
		const FBFKeyBindingTable T;
		FBFTestInputs In;
		In.KbDown.Add(EKeys::W);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("W -> Throttle/Pitch +1"), R.Throttle == 1.f && R.Pitch == 1.f && R.Steer == 0.f && R.Yaw == 0.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::S); R = In.Build(T);
		TestTrue(TEXT("S -> Throttle/Pitch -1"), R.Throttle == -1.f && R.Pitch == -1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::D); R = In.Build(T);
		TestTrue(TEXT("D -> Steer/Yaw +1"), R.Steer == 1.f && R.Yaw == 1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::A); R = In.Build(T);
		TestTrue(TEXT("A -> Steer/Yaw -1"), R.Steer == -1.f && R.Yaw == -1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::E); R = In.Build(T);
		TestTrue(TEXT("E (Freeroll rechts) -> Roll/AirRoll +1"), R.Roll == 1.f && R.AirRoll == 1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::Q); R = In.Build(T);
		TestTrue(TEXT("Q (Freeroll links) -> Roll/AirRoll -1"), R.Roll == -1.f && R.AirRoll == -1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::SpaceBar); R = In.Build(T);
		TestTrue(TEXT("Leertaste -> Jump"), R.Jump && !R.Boost && !R.Drift);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::LeftShift); R = In.Build(T);
		TestTrue(TEXT("LeftShift -> Boost"), R.Boost && !R.Jump && !R.Drift);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::LeftControl); R = In.Build(T);
		TestTrue(TEXT("LeftControl -> Drift"), R.Drift && !R.Jump && !R.Boost);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::W); In.KbDown.Add(EKeys::S); R = In.Build(T);
		TestTrue(TEXT("W+S -> Throttle 0"), R.Throttle == 0.f && R.Pitch == 0.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::C); In.KbDown.Add(EKeys::Tab); R = In.Build(T);
		TestTrue(TEXT("C/Tab -> keine Fahr-Achse"), R.Throttle == 0.f && R.Steer == 0.f && R.Roll == 0.f && !R.Jump && !R.Boost && !R.Drift);
	}

	// Controller-Achsen/Buttons mit Standardbelegung.
	{
		const FBFKeyBindingTable T;
		FBFTestInputs In;
		In.PadRaw.Add(EKeys::Gamepad_LeftY, 1.f);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("LeftY hoch -> Pitch +1 (wie W)"), R.Pitch == 1.f && R.Throttle == 0.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftY, -1.f); R = In.Build(T);
		TestTrue(TEXT("LeftY runter -> Pitch -1"), R.Pitch == -1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftX, 1.f); R = In.Build(T);
		TestTrue(TEXT("LeftX rechts -> Steer/Yaw +1"), R.Steer == 1.f && R.Yaw == 1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftX, 0.625f); R = In.Build(T);
		TestTrue(TEXT("LeftX 0.625 -> 0.5 (Deadzone-Rescale)"), FMath::IsNearlyEqual(R.Steer, 0.5f, 1e-5f) && FMath::IsNearlyEqual(R.Yaw, 0.5f, 1e-5f));
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftX, 0.2f); R = In.Build(T);
		TestTrue(TEXT("LeftX unter Deadzone -> 0"), R.Steer == 0.f && R.Yaw == 0.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_RightX, 1.f); R = In.Build(T);
		TestTrue(TEXT("RightX -> nur Kamera, keine Fahrzeugeingabe"), R.Roll == 0.f && R.AirRoll == 0.f && R.Yaw == 0.f && R.Steer == 0.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f); In.PadRaw.Add(EKeys::Gamepad_LeftX, -1.f); R = In.Build(T);
		TestTrue(TEXT("X + LeftX links -> Roll/AirRoll -1, kein Gieren, Lenken bleibt"), R.Roll == -1.f && R.AirRoll == -1.f && R.Yaw == 0.f && R.Steer == -1.f && R.Drift);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_RightTrigger, 1.f); R = In.Build(T);
		TestTrue(TEXT("RT -> Throttle +1"), R.Throttle == 1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftTrigger, 1.f); R = In.Build(T);
		TestTrue(TEXT("LT -> Throttle -1"), R.Throttle == -1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_RightTrigger, 1.f); In.PadRaw.Add(EKeys::Gamepad_LeftTrigger, 1.f); R = In.Build(T);
		TestTrue(TEXT("RT+LT -> Throttle 0"), R.Throttle == 0.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Bottom, 1.f); R = In.Build(T);
		TestTrue(TEXT("A -> PadJump"), R.Jump && !R.Boost && !R.Drift);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Right, 1.f); R = In.Build(T);
		TestTrue(TEXT("B -> PadBoost"), R.Boost && !R.Jump && !R.Drift);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f); R = In.Build(T);
		TestTrue(TEXT("X -> PadDrift"), R.Drift && !R.Jump && !R.Boost);
		// Freeroll am Controller: LB rollt links, RB rechts (zusaetzlich zur Roll-Achse).
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftShoulder, 1.f); R = In.Build(T);
		TestTrue(TEXT("LB -> Freeroll links (Roll -1)"), R.Roll == -1.f && R.AirRoll == -1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_RightShoulder, 1.f); R = In.Build(T);
		TestTrue(TEXT("RB -> Freeroll rechts (Roll +1)"), R.Roll == 1.f && R.AirRoll == 1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f); In.PadRaw.Add(EKeys::Gamepad_LeftX, 0.5f); In.PadRaw.Add(EKeys::Gamepad_RightShoulder, 1.f); R = In.Build(T);
		TestTrue(TEXT("X + LeftX 0.5 + RB -> Roll auf 1 geklemmt"), R.Roll == 1.f && R.AirRoll == 1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f); In.PadRaw.Add(EKeys::Gamepad_LeftX, -0.5f); In.PadRaw.Add(EKeys::Gamepad_RightShoulder, 1.f); R = In.Build(T);
		TestTrue(TEXT("X + LeftX -0.5 + RB -> gegenlaeufig (Roll 2/3)"), FMath::IsNearlyEqual(R.Roll, 2.f / 3.f, 1e-4f));
	}

	// Tastatur-Vorrang bleibt: gedrueckte Tastaturtaste schlaegt die Gamepad-Achse.
	{
		const FBFKeyBindingTable T;
		FBFTestInputs In;
		In.KbDown.Add(EKeys::W);
		In.PadRaw.Add(EKeys::Gamepad_LeftTrigger, 1.f);
		In.PadRaw.Add(EKeys::Gamepad_LeftX, -1.f);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("W schlaegt LT -> Throttle/Pitch +1"), R.Throttle == 1.f && R.Pitch == 1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::Q);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f); In.PadRaw.Add(EKeys::Gamepad_LeftX, 1.f);
		R = In.Build(T);
		TestTrue(TEXT("Q schlaegt X + LeftX -> Roll -1"), R.Roll == -1.f && R.AirRoll == -1.f);
	}

	// Mehrfachbelegung einer Aktion (hinzufuegen/entfernen, ODER-Verknuepfung).
	{
		FBFKeyBindingTable T;
		FString Msg;
		TestTrue(TEXT("Forward += Up (Added)"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::Up, &Msg) == EBFBindingEditResult::Added && !Msg.IsEmpty());
		TestTrue(TEXT("Forward hat W und Up"), T.HasKey(EBFKeyAction::Forward, EKeys::W) && T.HasKey(EBFKeyAction::Forward, EKeys::Up) && T.NumBindings(EBFKeyAction::Forward) == 2);
		FBFTestInputs In;
		In.KbDown.Add(EKeys::Up);
		TestTrue(TEXT("Up -> Throttle +1"), In.Build(T).Throttle == 1.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::W);
		TestTrue(TEXT("W bleibt aktiv"), In.Build(T).Throttle == 1.f);
		TestTrue(TEXT("Forward -= W (Removed)"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::W, &Msg) == EBFBindingEditResult::Removed && !T.HasKey(EBFKeyAction::Forward, EKeys::W));
		In.KbDown.Reset(); In.KbDown.Add(EKeys::W);
		TestTrue(TEXT("W entfernt -> keine Eingabe"), In.Build(T).Throttle == 0.f);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::Up);
		TestTrue(TEXT("Up bleibt -> Throttle +1"), In.Build(T).Throttle == 1.f);
		// Dritten Platz fuellen, vierter wird abgelehnt (Full).
		TestTrue(TEXT("Forward += I"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::I, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Forward += F"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::F, &Msg) == EBFBindingEditResult::Added);
		const FBFKeyBindingTable Before = T;
		TestTrue(TEXT("4. Belegung -> Full"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::K, &Msg) == EBFBindingEditResult::Full && !Msg.IsEmpty());
		TestTrue(TEXT("Tabelle bei Full unveraendert"), BFTestSameTable(T, Before));
	}

	// Gleiche Eingabe darf mehrere Aktionen ausloesen (keine Tausch-Regel).
	{
		FBFKeyBindingTable T;
		FString Msg;
		TestTrue(TEXT("Boost += E (belegt bei Freeroll rechts)"), BFToggleKeyBinding(T, EBFKeyAction::Boost, EKeys::E, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Freeroll rechts bleibt E"), T.HasKey(EBFKeyAction::FreeRollRight, EKeys::E));
		TestTrue(TEXT("Boost hat Shift links + E"), T.HasKey(EBFKeyAction::Boost, EKeys::LeftShift) && T.HasKey(EBFKeyAction::Boost, EKeys::E));
		TestTrue(TEXT("Meldung nennt Mitwirkung"), Msg.Contains(TEXT("Freeroll rechts")));
		FBFTestInputs In;
		In.KbDown.Add(EKeys::E);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("E -> Boost UND Roll +1"), R.Boost && R.Roll == 1.f && R.AirRoll == 1.f);
		// W auf Rechts lenken: W faehrt und lenkt gleichzeitig.
		TestTrue(TEXT("SteerRight += W"), BFToggleKeyBinding(T, EBFKeyAction::SteerRight, EKeys::W) == EBFBindingEditResult::Added);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::W);
		R = In.Build(T);
		TestTrue(TEXT("W -> Throttle +1 und Steer/Yaw +1"), R.Throttle == 1.f && R.Steer == 1.f && R.Yaw == 1.f);
	}

	// Controller umbelegen: Button, Achse, Mehrfachbelegung, Achse zu Button.
	{
		FBFKeyBindingTable T;
		FString Msg;
		// PadJump: A entfernen, Y hinzufuegen (Y bleibt zusaetzlich PadBallCam).
		TestTrue(TEXT("PadJump -= A"), BFToggleKeyBinding(T, EBFKeyAction::PadJump, EKeys::Gamepad_FaceButton_Bottom, &Msg) == EBFBindingEditResult::Removed);
		TestTrue(TEXT("PadJump += Y"), BFToggleKeyBinding(T, EBFKeyAction::PadJump, EKeys::Gamepad_FaceButton_Top, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("PadBallCam bleibt Y"), T.HasKey(EBFKeyAction::PadBallCam, EKeys::Gamepad_FaceButton_Top));
		FBFTestInputs In;
		In.PadRaw.Add(EKeys::Gamepad_FaceButton_Bottom, 1.f);
		TestTrue(TEXT("A -> kein Jump mehr"), !In.Build(T).Jump);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Top, 1.f);
		TestTrue(TEXT("Y -> Jump"), In.Build(T).Jump);
		// Air-Roll von X auf L3 umbelegen; Stick-Achsen sind keine Haltetasten.
		TestTrue(TEXT("Air-Roll -= X"), BFToggleKeyBinding(T, EBFKeyAction::PadRoll, EKeys::Gamepad_FaceButton_Left, &Msg) == EBFBindingEditResult::Removed);
		TestTrue(TEXT("Air-Roll lehnt RightX ab"), BFToggleKeyBinding(T, EBFKeyAction::PadRoll, EKeys::Gamepad_RightX, &Msg) == EBFBindingEditResult::InvalidKey && Msg.Contains(TEXT("Air-Roll")));
		TestTrue(TEXT("Air-Roll += L3"), BFToggleKeyBinding(T, EBFKeyAction::PadRoll, EKeys::Gamepad_LeftThumbstick, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("PadSteer bleibt LeftX"), T.HasKey(EBFKeyAction::PadSteer, EKeys::Gamepad_LeftX));
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftX, 0.625f); In.PadRaw.Add(EKeys::Gamepad_LeftThumbstick, 1.f);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("L3 + LeftX -> Steer und Roll je 0.5"), FMath::IsNearlyEqual(R.Steer, 0.5f, 1e-5f) && FMath::IsNearlyEqual(R.Roll, 0.5f, 1e-5f) && FMath::IsNearlyEqual(R.AirRoll, 0.5f, 1e-5f));
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f); In.PadRaw.Add(EKeys::Gamepad_LeftX, 1.f);
		TestTrue(TEXT("X rollt nicht mehr"), In.Build(T).Roll == 0.f && In.Build(T).Yaw == 1.f);
		// PadSteer auf Button legen: Button wirkt in Plus-Richtung (rechts).
		TestTrue(TEXT("PadSteer -= LeftX"), BFToggleKeyBinding(T, EBFKeyAction::PadSteer, EKeys::Gamepad_LeftX, &Msg) == EBFBindingEditResult::Removed);
		TestTrue(TEXT("PadSteer += D-Pad rechts"), BFToggleKeyBinding(T, EBFKeyAction::PadSteer, EKeys::Gamepad_DPad_Right, &Msg) == EBFBindingEditResult::Added);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_DPad_Right, 1.f);
		R = In.Build(T);
		TestTrue(TEXT("D-Pad rechts -> Steer/Yaw +1, Roll 0"), R.Steer == 1.f && R.Yaw == 1.f && R.Roll == 0.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_LeftX, -1.f);
		TestTrue(TEXT("LeftX ohne PadSteer -> Steer 0"), In.Build(T).Steer == 0.f);
		// Gas zusaetzlich auf Taste (Mehrfachbelegung Trigger + Button).
		TestTrue(TEXT("PadThrottle += A"), BFToggleKeyBinding(T, EBFKeyAction::PadThrottle, EKeys::Gamepad_FaceButton_Bottom, &Msg) == EBFBindingEditResult::Added);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Bottom, 1.f);
		TestTrue(TEXT("A -> Throttle +1 (Zusatzbelegung)"), In.Build(T).Throttle == 1.f);
		In.PadRaw.Reset(); In.PadRaw.Add(EKeys::Gamepad_RightTrigger, 0.5f);
		TestTrue(TEXT("RT 0.5 -> Throttle 0.5 (weiter aktiv)"), FMath::IsNearlyEqual(In.Build(T).Throttle, 0.5f, 1e-5f));
	}

	// Freeroll ist gemeinsame Aktion: Tastatur- und Controller-Belegung pflegbar.
	{
		FBFKeyBindingTable T;
		FString Msg;
		TestTrue(TEXT("Freeroll links -= Q"), BFToggleKeyBinding(T, EBFKeyAction::FreeRollLeft, EKeys::Q, &Msg) == EBFBindingEditResult::Removed);
		TestTrue(TEXT("LB bleibt fuer Freeroll links"), T.Get(EBFKeyAction::FreeRollLeft, 0) == EKeys::Gamepad_LeftShoulder);
		TestTrue(TEXT("Freeroll links += F (Tastatur)"), BFToggleKeyBinding(T, EBFKeyAction::FreeRollLeft, EKeys::F, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Freeroll links += X (Controller-Button)"), BFToggleKeyBinding(T, EBFKeyAction::FreeRollLeft, EKeys::Gamepad_FaceButton_Left, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Freeroll links hat 3 Belegungen"), T.NumBindings(EBFKeyAction::FreeRollLeft) == 3);
		FBFTestInputs In;
		In.KbDown.Add(EKeys::F);
		TestTrue(TEXT("F -> Roll -1"), In.Build(T).Roll == -1.f);
		In.KbDown.Reset(); In.PadRaw.Add(EKeys::Gamepad_FaceButton_Left, 1.f);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("X -> Roll -1 und Drift"), R.Roll == -1.f && R.Drift);
	}

	// Unzulaessige Eingaben je Aktionsart; reservierte Tasten bleiben unveraendert.
	{
		FBFKeyBindingTable T;
		const FBFKeyBindingTable Before = T;
		FString Msg;
		TestTrue(TEXT("Tastatur + Esc abgelehnt"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::Escape, &Msg) == EBFBindingEditResult::InvalidKey && !Msg.IsEmpty());
		TestTrue(TEXT("Tastatur + Gamepad abgelehnt"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::Gamepad_FaceButton_Bottom, &Msg) == EBFBindingEditResult::InvalidKey);
		TestTrue(TEXT("Tastatur + Mausachse abgelehnt"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::MouseX, &Msg) == EBFBindingEditResult::InvalidKey);
		TestTrue(TEXT("Controller + Tastatur abgelehnt"), BFToggleKeyBinding(T, EBFKeyAction::PadJump, EKeys::W, &Msg) == EBFBindingEditResult::InvalidKey);
		TestTrue(TEXT("Controller + Start abgelehnt"), BFToggleKeyBinding(T, EBFKeyAction::PadJump, EKeys::Gamepad_Special_Right, &Msg) == EBFBindingEditResult::InvalidKey);
		TestTrue(TEXT("Freeroll + Esc abgelehnt"), BFToggleKeyBinding(T, EBFKeyAction::FreeRollLeft, EKeys::Escape, &Msg) == EBFBindingEditResult::InvalidKey);
		TestTrue(TEXT("Tabelle nach Ablehnungen unveraendert"), BFTestSameTable(T, Before));
		TestTrue(TEXT("W zulaessig (Tastatur)"), BFIsRebindableKey(EKeys::W));
		TestTrue(TEXT("Esc nicht zulaessig"), !BFIsRebindableKey(EKeys::Escape));
		TestTrue(TEXT("A zulaessig (Controller)"), BFIsRebindablePadKey(EKeys::Gamepad_FaceButton_Bottom));
		TestTrue(TEXT("LeftX zulaessig (Controller-Achse)"), BFIsRebindablePadKey(EKeys::Gamepad_LeftX));
		TestTrue(TEXT("Start nicht zulaessig (Controller)"), !BFIsRebindablePadKey(EKeys::Gamepad_Special_Right));
		TestTrue(TEXT("W nicht zulaessig (Controller)"), !BFIsRebindablePadKey(EKeys::W));
		TestTrue(TEXT("Achsen-Erkennung"), BFIsGamepadAxisKey(EKeys::Gamepad_RightX) && BFIsGamepadAxisKey(EKeys::Gamepad_LeftTrigger) && !BFIsGamepadAxisKey(EKeys::Gamepad_FaceButton_Bottom));
	}

	// Mausbelegung (Issue #1): linke/rechte Maustaste u.a. als Tastatur-Eingabe.
	{
		FBFKeyBindingTable T;
		FString Msg;
		TestTrue(TEXT("Forward += Maus links"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::LeftMouseButton, &Msg) == EBFBindingEditResult::Added && !Msg.IsEmpty());
		TestTrue(TEXT("Jump += Maus rechts"), BFToggleKeyBinding(T, EBFKeyAction::Jump, EKeys::RightMouseButton, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Boost += Maus Mitte"), BFToggleKeyBinding(T, EBFKeyAction::Boost, EKeys::MiddleMouseButton, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Forward hat W + Maus links"), T.HasKey(EBFKeyAction::Forward, EKeys::W) && T.HasKey(EBFKeyAction::Forward, EKeys::LeftMouseButton) && T.NumBindings(EBFKeyAction::Forward) == 2);
		FBFTestInputs In;
		In.KbDown.Add(EKeys::LeftMouseButton);
		FBFInput R = In.Build(T);
		TestTrue(TEXT("Maus links -> Throttle/Pitch +1"), R.Throttle == 1.f && R.Pitch == 1.f && !R.Jump && !R.Boost);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::RightMouseButton);
		R = In.Build(T);
		TestTrue(TEXT("Maus rechts -> Jump"), R.Jump && !R.Boost && !R.Drift);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::MiddleMouseButton);
		TestTrue(TEXT("Maus Mitte -> Boost"), In.Build(T).Boost);
		In.KbDown.Reset(); In.KbDown.Add(EKeys::LeftMouseButton); In.KbDown.Add(EKeys::W);
		TestTrue(TEXT("Maus links entfernen"), BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::LeftMouseButton, &Msg) == EBFBindingEditResult::Removed && !T.HasKey(EBFKeyAction::Forward, EKeys::LeftMouseButton));
		TestTrue(TEXT("W bleibt -> Throttle +1"), In.Build(T).Throttle == 1.f);
		TestTrue(TEXT("Controller-Aktion lehnt Maus links ab"), BFToggleKeyBinding(T, EBFKeyAction::PadJump, EKeys::LeftMouseButton, &Msg) == EBFBindingEditResult::InvalidKey);
		TestTrue(TEXT("Freeroll nimmt Daumen-Maustaste an"), BFToggleKeyBinding(T, EBFKeyAction::FreeRollRight, EKeys::ThumbMouseButton, &Msg) == EBFBindingEditResult::Added);
		TestTrue(TEXT("Maus-Tasten zulaessig (Tastatur)"), BFIsRebindableKey(EKeys::LeftMouseButton) && BFIsRebindableKey(EKeys::RightMouseButton) && BFIsRebindableKey(EKeys::MiddleMouseButton) && BFIsRebindableKey(EKeys::ThumbMouseButton) && BFIsRebindableKey(EKeys::ThumbMouseButton2));
		TestTrue(TEXT("Mausachsen nicht zulaessig"), !BFIsRebindableKey(EKeys::MouseX) && !BFIsRebindableKey(EKeys::MouseY));
		TestTrue(TEXT("Anzeige Maus links/rechts/Mitte/4"), BFKeyDisplayName(EKeys::LeftMouseButton) == TEXT("Maus links") && BFKeyDisplayName(EKeys::RightMouseButton) == TEXT("Maus rechts") && BFKeyDisplayName(EKeys::MiddleMouseButton) == TEXT("Maus Mitte") && BFKeyDisplayName(EKeys::ThumbMouseButton) == TEXT("Maus 4"));
		// Zeilenformat: Mausbelegung speichern, laden und als Eingabe lesen.
		FBFKeyBindingTable Saved;
		BFToggleKeyBinding(Saved, EBFKeyAction::Forward, EKeys::LeftMouseButton);
		BFToggleKeyBinding(Saved, EBFKeyAction::Jump, EKeys::RightMouseButton);
		const FString Text = BFSerializeKeyBindings(Saved);
		TestTrue(TEXT("Zeile Forward=W,LeftMouseButton"), Text.Contains(TEXT("Key.Forward=W,LeftMouseButton")));
		TestTrue(TEXT("Zeile Jump=SpaceBar,RightMouseButton"), Text.Contains(TEXT("Key.Jump=SpaceBar,RightMouseButton")));
		FBFKeyBindingTable Loaded;
		TestTrue(TEXT("Maus-Zeile laden"), BFApplyKeyBindingLine(TEXT("Key.Forward"), TEXT("W,LeftMouseButton"), Loaded) && Loaded.HasKey(EBFKeyAction::Forward, EKeys::LeftMouseButton));
		FKey MouseKey;
		TestTrue(TEXT("Name LeftMouseButton"), BFKeyNameToKey(TEXT("LeftMouseButton"), MouseKey) && MouseKey == EKeys::LeftMouseButton);
		FBFTestInputs In2;
		In2.KbDown.Add(EKeys::LeftMouseButton);
		TestTrue(TEXT("geladene Mausbelegung wirkt"), In2.Build(Loaded).Throttle == 1.f);
	}

	// Standard wiederherstellen.
	{
		FBFKeyBindingTable T;
		BFToggleKeyBinding(T, EBFKeyAction::Forward, EKeys::Up);
		BFToggleKeyBinding(T, EBFKeyAction::PadJump, EKeys::Gamepad_FaceButton_Top);
		T.ResetDefaults();
		TestTrue(TEXT("ResetDefaults = Standard"), BFTestSameTable(T, FBFKeyBindingTable()));
	}

	// Kennungen, Tastennamen, Anzeige.
	{
		for (int32 i = 0; i < BFKeyActionCount; ++i)
		{
			const EBFKeyAction A = static_cast<EBFKeyAction>(i);
			EBFKeyAction Out = EBFKeyAction::Count;
			TestTrue(TEXT("Id -> Aktion"), BFKeyActionFromId(BFKeyActionId(A), Out) && Out == A);
			TestTrue(TEXT("Label nicht leer"), FCString::Strlen(BFKeyActionLabel(A)) > 0);
		}
		EBFKeyAction Out;
		TestTrue(TEXT("Alt-Id RollLeft -> Freeroll links"), BFKeyActionFromId(TEXT("RollLeft"), Out) && Out == EBFKeyAction::FreeRollLeft);
		TestTrue(TEXT("Alt-Id RollRight -> Freeroll rechts"), BFKeyActionFromId(TEXT("RollRight"), Out) && Out == EBFKeyAction::FreeRollRight);
		TestTrue(TEXT("Unbekannte Id"), !BFKeyActionFromId(TEXT("Nope"), Out));
		FKey K;
		TestTrue(TEXT("Name SpaceBar"), BFKeyNameToKey(TEXT("SpaceBar"), K) && K == EKeys::SpaceBar);
		TestTrue(TEXT("Name Gamepad_LeftX"), BFKeyNameToKey(TEXT("Gamepad_LeftX"), K) && K == EKeys::Gamepad_LeftX);
		TestTrue(TEXT("Name Escape abgelehnt"), !BFKeyNameToKey(TEXT("Escape"), K));
		TestTrue(TEXT("Name Start abgelehnt"), !BFKeyNameToKey(TEXT("Gamepad_Special_Right"), K));
		TestTrue(TEXT("Name leer/Unsinn abgelehnt"), !BFKeyNameToKey(TEXT(""), K) && !BFKeyNameToKey(TEXT("GibtEsNicht"), K));
		TestTrue(TEXT("Anzeige Leertaste"), BFKeyDisplayName(EKeys::SpaceBar) == TEXT("Leertaste"));
		TestTrue(TEXT("Anzeige W"), BFKeyDisplayName(EKeys::W) == TEXT("W"));
		TestTrue(TEXT("Anzeige Shift links"), BFKeyDisplayName(EKeys::LeftShift) == TEXT("Shift links"));
		TestTrue(TEXT("Anzeige A (Gamepad)"), BFKeyDisplayName(EKeys::Gamepad_FaceButton_Bottom) == TEXT("A"));
		TestTrue(TEXT("Anzeige LB"), BFKeyDisplayName(EKeys::Gamepad_LeftShoulder) == TEXT("LB"));
		TestTrue(TEXT("Anzeige RT"), BFKeyDisplayName(EKeys::Gamepad_RightTrigger) == TEXT("RT"));
		TestTrue(TEXT("Anzeige Linker Stick X"), BFKeyDisplayName(EKeys::Gamepad_LeftX) == TEXT("Linker Stick X"));
	}

	// Zeilenformat fuer blechfussball_settings.txt (Mehrfachbelegung, Alt-Ids, leer).
	{
		FBFKeyBindingTable Saved;
		BFToggleKeyBinding(Saved, EBFKeyAction::Forward, EKeys::Up);          // W,Up
		BFToggleKeyBinding(Saved, EBFKeyAction::Boost, EKeys::E);           // LeftShift,E
		BFToggleKeyBinding(Saved, EBFKeyAction::PadJump, EKeys::Gamepad_FaceButton_Bottom); // entfernt A
		BFToggleKeyBinding(Saved, EBFKeyAction::ResetCar, EKeys::T);        // leer
		const FString Text = BFSerializeKeyBindings(Saved);
		TestTrue(TEXT("Zeile Key.Forward=W,Up"), Text.Contains(TEXT("Key.Forward=W,Up")));
		TestTrue(TEXT("Zeile Key.Boost=LeftShift,E"), Text.Contains(TEXT("Key.Boost=LeftShift,E")));
		TestTrue(TEXT("Zeile Freeroll mit Tastatur+Controller"), Text.Contains(TEXT("Key.FreeRollLeft=Q,Gamepad_LeftShoulder")));
		TestTrue(TEXT("Zeile PadJump leer"), Text.Contains(TEXT("Key.PadJump=\n")));
		TestTrue(TEXT("Zeile PadAirRoll=X"), Text.Contains(TEXT("Key.PadAirRoll=Gamepad_FaceButton_Left")));
		{
			// Alte Dateien (vor P16) legten Rollen auf den rechten Stick: Zeile verfaellt.
			FBFKeyBindingTable Old;
			TestTrue(TEXT("Alt-Zeile PadRoll=RightX ignoriert"), !BFApplyKeyBindingLine(TEXT("Key.PadRoll"), TEXT("Gamepad_RightX"), Old) && BFTestSameTable(Old, FBFKeyBindingTable()));
		}

		// Hin- und Rueckweg (wie BFSettingsData::Load).
		FBFKeyBindingTable Loaded;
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
		TestTrue(TEXT("PadJump nach Laden leer"), Loaded.NumBindings(EBFKeyAction::PadJump) == 0);

		// Einzelne Zeilen: fremde Zeilen unberuehrt, ungueltige Werte schuetzen den Standard.
		FBFKeyBindingTable T;
		TestTrue(TEXT("Fremde Zeile -> false"), !BFApplyKeyBindingLine(TEXT("PlayerName"), TEXT("Max"), T));
		TestTrue(TEXT("Unbekannte Aktion -> false"), !BFApplyKeyBindingLine(TEXT("Key.Nope"), TEXT("W"), T));
		TestTrue(TEXT("Key.Jump=F uebernommen"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT("F"), T) && T.Get(EBFKeyAction::Jump, 0) == EKeys::F && T.NumBindings(EBFKeyAction::Jump) == 1);
		TestTrue(TEXT("Key.Jump=Unsinn -> unveraendert"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT("GibtEsNicht"), T) && T.Get(EBFKeyAction::Jump, 0) == EKeys::F);
		TestTrue(TEXT("Key.Jump=Escape ungueltig -> unveraendert"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT("Escape"), T) && T.Get(EBFKeyAction::Jump, 0) == EKeys::F);
		TestTrue(TEXT("Key.Jump=W (Doppelbelegung erlaubt)"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT("W,SpaceBar"), T) && T.Get(EBFKeyAction::Jump, 0) == EKeys::W && T.Get(EBFKeyAction::Jump, 1) == EKeys::SpaceBar && T.Get(EBFKeyAction::Forward, 0) == EKeys::W);
		TestTrue(TEXT("Key.Jump= leer -> geleert"), BFApplyKeyBindingLine(TEXT("Key.Jump"), TEXT(""), T) && T.NumBindings(EBFKeyAction::Jump) == 0);
		// Alte Ids RollLeft/RollRight: ergaenzen, Standard LB/RB bleibt erhalten.
		TestTrue(TEXT("Alt-Zeile RollLeft=Q"), BFApplyKeyBindingLine(TEXT("Key.RollLeft"), TEXT("Q"), T) && T.Get(EBFKeyAction::FreeRollLeft, 0) == EKeys::Q && T.Get(EBFKeyAction::FreeRollLeft, 1) == EKeys::Gamepad_LeftShoulder);
		TestTrue(TEXT("Alt-Zeile RollLeft=F"), BFApplyKeyBindingLine(TEXT("Key.RollLeft"), TEXT("F"), T) && T.NumBindings(EBFKeyAction::FreeRollLeft) == 3 && T.Get(EBFKeyAction::FreeRollLeft, 2) == EKeys::F);
	}
	return true;
}
