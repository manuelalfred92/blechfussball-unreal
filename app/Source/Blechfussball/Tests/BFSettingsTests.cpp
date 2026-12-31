// N2: Nachtmodus (Parser, Vorrang, Tag-Preset). Schreibt NICHT in die
// echte Einstellungsdatei und erzeugt keine Welt.
#include "../BFArena.h"
#include "../BFSettings.h"
#include "../BFGraphics.h"
#include "HAL/IConsoleManager.h"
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

	// Tag-Preset = G2-Werte, L10: Fill/SkyLight/Flutlicht fuer den Schattenwurf angehoben; Nacht weicht ab.
	const FBFLightPreset& Day = BFArena::GetLightPreset(false);
	const FBFLightPreset& Night = BFArena::GetLightPreset(true);
	TestTrue(TEXT("Tag: Sonne 3.2"), FMath::Abs(Day.SunIntensity - 3.2f) < 1e-4f);
	TestTrue(TEXT("Tag: Bounce 1.5 / Fill 1.10 (L10)"), FMath::Abs(Day.BounceIntensity - 1.5f) < 1e-4f && FMath::Abs(Day.FillIntensity - 1.10f) < 1e-4f);
	TestTrue(TEXT("Tag: SkyLight 1.50 (L10) / Himmel 1.12 / Tint weiss"), FMath::Abs(Day.SkyLightIntensity - 1.50f) < 1e-4f && FMath::Abs(Day.SkyIntensity - 1.12f) < 1e-4f && FMath::Abs(Day.SkyTint.R - 1.f) < 1e-4f && FMath::Abs(Day.SkyTint.G - 1.f) < 1e-4f && FMath::Abs(Day.SkyTint.B - 1.f) < 1e-4f);
	TestTrue(TEXT("Tag: Flutlicht 12000/6500 (L10)"), FMath::Abs(Day.FloodIntensity - 12000.f) < 1e-3f && FMath::Abs(Day.FloodRadius - 6500.f) < 1e-3f);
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

// L2: Grafikmenue (Aufloesung, FPS-Limit, TSR-Stufe, Detailstufe). Schreibt
// nicht in die Einstellungsdatei; setzt t.MaxFPS nur kurz und stellt es wieder her.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSettingsGraphics, TEXT("Blechfussball.Settings.Graphics"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFSettingsGraphics::RunTest(const FString& Parameters)
{
	// Aufloesungen: 1080p, 1440p, 4K; 3 x 4 = 12 Kombinationen mit dem FPS-Limit.
	TestTrue(TEXT("Aufloesung 0 = 1920x1080"), BFGraphics::ResolutionSize(0) == FIntPoint(1920, 1080));
	TestTrue(TEXT("Aufloesung 1 = 2560x1440"), BFGraphics::ResolutionSize(1) == FIntPoint(2560, 1440));
	TestTrue(TEXT("Aufloesung 2 = 3840x2160"), BFGraphics::ResolutionSize(2) == FIntPoint(3840, 2160));
	TestEqual(TEXT("12 Kombinationen"), BFGraphics::ResolutionCount * BFGraphics::FpsLimitCount, 12);

	// FPS-Limits (Obergrenze): 60, 100, 120, 240; Standard 120.
	TestEqual(TEXT("FPS 0 = 60"), BFGraphics::FpsLimitAt(0), 60);
	TestEqual(TEXT("FPS 1 = 100"), BFGraphics::FpsLimitAt(1), 100);
	TestEqual(TEXT("FPS 2 = 120"), BFGraphics::FpsLimitAt(2), 120);
	TestEqual(TEXT("FPS 3 = 240"), BFGraphics::FpsLimitAt(3), 240);
	TestEqual(TEXT("Zyklus 60 -> 100"), BFGraphics::NextFpsLimit(60), 100);
	TestEqual(TEXT("Zyklus 120 -> 240"), BFGraphics::NextFpsLimit(120), 240);
	TestEqual(TEXT("Zyklus 240 -> 60"), BFGraphics::NextFpsLimit(240), 60);
	TestEqual(TEXT("ungueltiges Limit 61 -> 120"), BFGraphics::ClampFpsLimit(61), 120);
	TestEqual(TEXT("Standard FPS-Limit 120"), BFSettingsData().FpsLimit, 120);

	// TSR-Stufen: Qualitaet 100 %, Ausgewogen 67 %, Leistung 50 %.
	TestTrue(TEXT("TSR 0 = 100 %"), FMath::IsNearlyEqual(BFGraphics::TsrScreenPercentage(0), 100.f, 1e-4f));
	TestTrue(TEXT("TSR 1 = 67 %"), FMath::IsNearlyEqual(BFGraphics::TsrScreenPercentage(1), 67.f, 1e-4f));
	TestTrue(TEXT("TSR 2 = 50 %"), FMath::IsNearlyEqual(BFGraphics::TsrScreenPercentage(2), 50.f, 1e-4f));
	TestEqual(TEXT("TSR ungueltig -> Qualitaet"), BFGraphics::ClampTsrStage(7), 0);
	TestEqual(TEXT("Standard TSR = Qualitaet"), BFSettingsData().TsrStage, 0);

	// Detailstufen: Niedrig/Mittel/Hoch; Standard Hoch (bisherige Optik).
	TestEqual(TEXT("Detail Standard Hoch"), BFGraphics::ClampDetail(BFSettingsData().DetailLevel), 2);
	TestEqual(TEXT("Detail ungueltig -> Hoch"), BFGraphics::ClampDetail(-4), 2);
	TestEqual(TEXT("Detail 0 = Niedrig"), BFGraphics::DetailLabel(0), FString(TEXT("Niedrig")));
	TestEqual(TEXT("Detail 2 = Hoch"), BFGraphics::DetailLabel(2), FString(TEXT("Hoch")));

	// L8: Raytracing in vier Stufen: AUS, Niedrig, Mittel, Hoch.
	TestEqual(TEXT("Raytracing 4 Stufen"), BFGraphics::RayTracingCount, 4);
	TestEqual(TEXT("Raytracing Standard AUS"), BFSettingsData().RayTracing, 0);
	TestEqual(TEXT("Raytracing 0 = AUS"), BFGraphics::RayTracingLabel(0), FString(TEXT("AUS")));
	TestEqual(TEXT("Raytracing 1 = Niedrig"), BFGraphics::RayTracingLabel(1), FString(TEXT("Niedrig")));
	TestEqual(TEXT("Raytracing 2 = Mittel"), BFGraphics::RayTracingLabel(2), FString(TEXT("Mittel")));
	TestEqual(TEXT("Raytracing 3 = Hoch"), BFGraphics::RayTracingLabel(3), FString(TEXT("Hoch")));
	TestEqual(TEXT("Raytracing Zyklus 0 -> 1"), BFGraphics::NextRayTracing(0), 1);
	TestEqual(TEXT("Raytracing Zyklus 2 -> 3"), BFGraphics::NextRayTracing(2), 3);
	TestEqual(TEXT("Raytracing Zyklus 3 -> 0"), BFGraphics::NextRayTracing(3), 0);
	TestEqual(TEXT("Raytracing ungueltig 9 -> 0"), BFGraphics::ClampRayTracing(9), 0);
	TestEqual(TEXT("Raytracing -2 -> 0"), BFGraphics::ClampRayTracing(-2), 0);

	// Aufloesung automatisch (-1): groesste der drei, die in den Bildschirm passt.
	TestEqual(TEXT("4K-Desktop -> 4K"), BFGraphics::DefaultResolutionForDesktop(3840, 2160), 2);
	TestEqual(TEXT("1440p-Desktop -> 1440p"), BFGraphics::DefaultResolutionForDesktop(2560, 1440), 1);
	TestEqual(TEXT("1080p-Desktop -> 1080p"), BFGraphics::DefaultResolutionForDesktop(1920, 1080), 0);
	TestEqual(TEXT("kleiner Desktop -> 1080p"), BFGraphics::DefaultResolutionForDesktop(1366, 768), 0);
	TestEqual(TEXT("Standard gespeichert = automatisch"), BFSettingsData().ScreenRes, BFGraphics::ResolutionAuto);
	TestEqual(TEXT("-1 bleibt automatisch"), BFGraphics::ClampStoredResolution(-1), BFGraphics::ResolutionAuto);
	TestEqual(TEXT("3 ungueltig -> automatisch"), BFGraphics::ClampStoredResolution(3), BFGraphics::ResolutionAuto);
	TestEqual(TEXT("1 bleibt 1"), BFGraphics::ClampStoredResolution(1), 1);
	TestEqual(TEXT("fester Index 4K bleibt 4K"), BFGraphics::ResolveResolution(2), 2);

	// FPS-Limit wirkt ueber t.MaxFPS (auch ohne Neustart; hier Testwert, danach zurueck).
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
	{
		const float Old = Var->GetFloat();
		BFGraphics::SetFrameLimitValue(100, TEXT("Test"));
		TestTrue(TEXT("t.MaxFPS = 100"), FMath::IsNearlyEqual(Var->GetFloat(), 100.f, 1e-3f));
		BFGraphics::SetFrameLimitValue(240, TEXT("Test"));
		TestTrue(TEXT("t.MaxFPS = 240"), FMath::IsNearlyEqual(Var->GetFloat(), 240.f, 1e-3f));
		Var->Set(Old, ECVF_SetByCode);
	}
	else
	{
		AddError(TEXT("t.MaxFPS nicht gefunden"));
	}
	return true;
}
