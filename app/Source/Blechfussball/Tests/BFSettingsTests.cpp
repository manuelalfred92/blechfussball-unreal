// N2: Nachtmodus (Parser, Vorrang, Tag-Preset). Schreibt NICHT in die
// echte Einstellungsdatei und erzeugt keine Welt.
#include "../BFArena.h"
#include "../BFSettings.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSettingsNightMode, TEXT("Blechfussball.Settings.NightMode"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFSettingsNightMode::RunTest(const FString& Parameters)
{
	// Parser: token-genau -bf.Night=0|1, sonst -1.
	TestTrue(TEXT("ohne Token -> -1"), BFParseNightModeFromCommandLine(TEXT("-autotrain -physics=rocketsim")) == -1);
	TestTrue(TEXT("-bf.Night=1 -> 1"), BFParseNightModeFromCommandLine(TEXT("-bf.Night=1")) == 1);
	TestTrue(TEXT("-bf.Night=0 -> 0"), BFParseNightModeFromCommandLine(TEXT("-bf.Night=0")) == 0);
	TestTrue(TEXT("-bf.Night=2 -> 1"), BFParseNightModeFromCommandLine(TEXT("-bf.Night=2")) == 1);
	TestTrue(TEXT("fremder Prefix -foo.Night=1 -> -1"), BFParseNightModeFromCommandLine(TEXT("-foo.Night=1")) == -1);
	TestTrue(TEXT("ohne Zahl -bf.Night=abc -> -1"), BFParseNightModeFromCommandLine(TEXT("-bf.Night=abc")) == -1);

	// Vorrang: CLI > Autoshot (Tag) > gespeicherte Einstellung.
	TestTrue(TEXT("CLI 1 schlaegt Autoshot/Saved"), BFResolveNightModeValue(1, true, false) == true);
	TestTrue(TEXT("CLI 0 schlaegt Saved 1"), BFResolveNightModeValue(0, false, true) == false);
	TestTrue(TEXT("Autoshot ohne CLI -> Tag"), BFResolveNightModeValue(-1, true, true) == false);
	TestTrue(TEXT("ohne CLI/Autoshot -> Saved"), BFResolveNightModeValue(-1, false, true) == true && BFResolveNightModeValue(-1, false, false) == false);

	// Tag-Preset = bisherige G2-Werte; Nacht weicht ab.
	const FBFLightPreset& Day = BFArena::GetLightPreset(false);
	const FBFLightPreset& Night = BFArena::GetLightPreset(true);
	TestTrue(TEXT("Tag: Sonne 3.2"), FMath::Abs(Day.SunIntensity - 3.2f) < 1e-4f);
	TestTrue(TEXT("Tag: Bounce 1.5 / Fill 0.95"), FMath::Abs(Day.BounceIntensity - 1.5f) < 1e-4f && FMath::Abs(Day.FillIntensity - 0.95f) < 1e-4f);
	TestTrue(TEXT("Tag: SkyLight 1.25 / Himmel 1.12 / Tint weiss"), FMath::Abs(Day.SkyLightIntensity - 1.25f) < 1e-4f && FMath::Abs(Day.SkyIntensity - 1.12f) < 1e-4f && FMath::Abs(Day.SkyTint.R - 1.f) < 1e-4f && FMath::Abs(Day.SkyTint.G - 1.f) < 1e-4f && FMath::Abs(Day.SkyTint.B - 1.f) < 1e-4f);
	TestTrue(TEXT("Tag: Flutlicht 10000/6500"), FMath::Abs(Day.FloodIntensity - 10000.f) < 1e-3f && FMath::Abs(Day.FloodRadius - 6500.f) < 1e-3f);
	TestTrue(TEXT("Tag: Nebel 0.0025"), FMath::Abs(Day.FogDensity - 0.0025f) < 1e-6f);
	TestTrue(TEXT("Nacht: dunkler Himmel/Sonne, staerkeres Flutlicht"), Night.SkyIntensity < Day.SkyIntensity && Night.SunIntensity < Day.SunIntensity && Night.FloodIntensity > Day.FloodIntensity && Night.FloodRadius > Day.FloodRadius);
	TestTrue(TEXT("Tag: LED 3.0 / PadBoost 1.0 / GoalLedBoost 1.0"), FMath::Abs(Day.LedIntensity - 3.0f) < 1e-4f && FMath::Abs(Day.PadBoost - 1.0f) < 1e-4f && FMath::Abs(Day.GoalLedBoost - 1.0f) < 1e-4f);
	TestTrue(TEXT("Nacht: LEDs/Pads/Torrahmen deutlich heller"), Night.LedIntensity > Day.LedIntensity * 2.f && Night.PadBoost > Day.PadBoost * 1.5f && Night.GoalLedBoost > Day.GoalLedBoost * 1.5f);
	return true;
}

// Issue #2/#3: Modus-Option Zerstörung (Standard AN) und Namensschild-Groesse
// (Standard 1,5 = 51 uu, geklemmt 0,5..3,0). Liest/schreibt keine Datei.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSettingsNameTagSize, TEXT("Blechfussball.Settings.NameTagSize"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFSettingsNameTagSize::RunTest(const FString& Parameters)
{
	const BFSettingsData Defaults;
	TestTrue(TEXT("Standard NameTagScale 1,5"), FMath::IsNearlyEqual(Defaults.NameTagScale, 1.5f, 1e-4f));
	TestTrue(TEXT("Standard Zerstörung AN"), Defaults.bDemolition);
	TestTrue(TEXT("Klemme unten 0,5"), FMath::IsNearlyEqual(BFClampNameTagScale(0.1f), 0.5f, 1e-4f));
	TestTrue(TEXT("Klemme oben 3,0"), FMath::IsNearlyEqual(BFClampNameTagScale(9.f), 3.0f, 1e-4f));
	TestTrue(TEXT("Weltgroesse Standard 1,0 = 34 uu"), FMath::IsNearlyEqual(BFNameTagWorldSize(1.f), 34.f, 1e-3f));
	TestTrue(TEXT("Weltgroesse 1,5 = 51 uu"), FMath::IsNearlyEqual(BFNameTagWorldSize(1.5f), 51.f, 1e-3f));
	TestTrue(TEXT("Weltgroesse geklemmt 3,0 = 102 uu"), FMath::IsNearlyEqual(BFNameTagWorldSize(9.f), 102.f, 1e-3f));
	return true;
}
