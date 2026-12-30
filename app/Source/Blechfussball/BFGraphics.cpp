#include "BFGraphics.h"
#include "BFSettings.h"
#include "BFGrass.h"
#include "DynamicRHI.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GenericPlatform/GenericApplication.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHIFeatureLevel.h"
#include "RHIGlobals.h"
#include "UnrealEngine.h"

namespace
{
	const int32 GFpsLimits[BFGraphics::FpsLimitCount] = { 60, 100, 120, 240 };
	const FIntPoint GResolutions[BFGraphics::ResolutionCount] = {
		FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160)
	};

	void SetCVarValue(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			// SetByCode: schlaegt Projekt-/INI-Vorgaben (z. B. r.Lumen.HardwareRayTracing=False),
			// eine spaetere Konsolen-Eingabe (SetByConsole) hat weiter Vorrang.
			Var->Set(Value, ECVF_SetByCode);
		}
	}

	FIntPoint DesktopSize()
	{
		// Neu abfragen: die Slate-Zwischenspeicherung (wie in
		// UGameUserSettings::GetDesktopResolution) liefert auf Bildschirmen mit
		// Windows-Skalierung logische statt physische Pixel.
		FDisplayMetrics Metrics;
		FDisplayMetrics::RebuildDisplayMetrics(Metrics);
		return FIntPoint(Metrics.PrimaryDisplayWidth, Metrics.PrimaryDisplayHeight);
	}

	bool CommandLineHasResolution(const FString& Cmd)
	{
		int32 Dummy = 0;
		return FParse::Value(*Cmd, TEXT("ResX="), Dummy) || FParse::Value(*Cmd, TEXT("ResY="), Dummy);
	}
}

namespace BFGraphics
{
	int32 ClampStoredResolution(int32 Value)
	{
		return (Value >= 0 && Value < ResolutionCount) ? Value : ResolutionAuto;
	}

	int32 ClampTsrStage(int32 Value)
	{
		return (Value >= 0 && Value < TsrStageCount) ? Value : 0;
	}

	int32 ClampDetail(int32 Value)
	{
		return (Value >= 0 && Value < DetailCount) ? Value : DefaultDetailLevel;
	}

	int32 ClampFpsLimit(int32 Value)
	{
		for (int32 i = 0; i < FpsLimitCount; ++i)
		{
			if (GFpsLimits[i] == Value) return Value;
		}
		return DefaultFpsLimit;
	}

	int32 FpsLimitAt(int32 Index)
	{
		return GFpsLimits[FMath::Clamp(Index, 0, FpsLimitCount - 1)];
	}

	int32 NextFpsLimit(int32 Current)
	{
		const int32 C = ClampFpsLimit(Current);
		for (int32 i = 0; i < FpsLimitCount; ++i)
		{
			if (GFpsLimits[i] == C) return GFpsLimits[(i + 1) % FpsLimitCount];
		}
		return GFpsLimits[0];
	}

	FIntPoint ResolutionSize(int32 Index)
	{
		return GResolutions[FMath::Clamp(Index, 0, ResolutionCount - 1)];
	}

	float TsrScreenPercentage(int32 Stage)
	{
		const float Percent[TsrStageCount] = { 100.f, 67.f, 50.f };
		return Percent[FMath::Clamp(Stage, 0, TsrStageCount - 1)];
	}

	int32 DefaultResolutionForDesktop(int32 Width, int32 Height)
	{
		(void)Width;
		// Groesste der drei Aufloesungen, die nicht groesser als der Bildschirm ist.
		if (Height >= 2160) return 2;
		if (Height >= 1440) return 1;
		return 0;
	}

	int32 DefaultResolutionIndex()
	{
		const FIntPoint Desktop = DesktopSize();
		return DefaultResolutionForDesktop(Desktop.X, Desktop.Y);
	}

	int32 ResolveResolution(int32 Stored)
	{
		return (Stored >= 0 && Stored < ResolutionCount) ? Stored : DefaultResolutionIndex();
	}

	FString ResolutionLabel(int32 Index)
	{
		switch (FMath::Clamp(Index, 0, ResolutionCount - 1))
		{
		case 0: return TEXT("1080p");
		case 1: return TEXT("1440p");
		default: return TEXT("4K");
		}
	}

	FString TsrLabel(int32 Stage)
	{
		switch (FMath::Clamp(Stage, 0, TsrStageCount - 1))
		{
		case 0: return TEXT("Qualität (100 %)");
		case 1: return TEXT("Ausgewogen (67 %)");
		default: return TEXT("Leistung (50 %)");
		}
	}

	FString DetailLabel(int32 Level)
	{
		switch (FMath::Clamp(Level, 0, DetailCount - 1))
		{
		case 0: return TEXT("Niedrig");
		case 1: return TEXT("Mittel");
		default: return TEXT("Hoch");
		}
	}

	int32 ClampRayTracing(int32 Value)
	{
		// Ungueltige Werte fallen auf AUS zurueck (nicht auf die hoechste Stufe).
		return (Value >= 0 && Value < RayTracingCount) ? Value : 0;
	}

	int32 NextRayTracing(int32 Current)
	{
		return (ClampRayTracing(Current) + 1) % RayTracingCount;
	}

	FString RayTracingLabel(int32 Level)
	{
		switch (ClampRayTracing(Level))
		{
		case 1: return TEXT("Niedrig");
		case 2: return TEXT("Mittel");
		case 3: return TEXT("Hoch");
		default: return TEXT("AUS");
		}
	}

	bool IsRayTracingSupported()
	{
		if (!GRHISupportsRayTracing) return false;
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing")))
		{
			return Var->GetInt() != 0;
		}
		return false;
	}

	void ApplyRayTracing(int32 Level)
	{
		const bool bSupported = IsRayTracingSupported();
		const int32 L = bSupported ? ClampRayTracing(Level) : 0;
		const int32 Hardware = (L > 0) ? 1 : 0;
		// LightingMode: 0 Surface Cache, 1 volle Trefferbeleuchtung (GI + Spiegelungen),
		// 2 Trefferbeleuchtung nur fuer Spiegelungen.
		const int32 LightingMode = (L == 3) ? 1 : (L == 2) ? 2 : 0;
		SetCVarValue(TEXT("r.Lumen.HardwareRayTracing"), static_cast<float>(Hardware));
		SetCVarValue(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), static_cast<float>(LightingMode));
		UE_LOG(LogTemp, Log, TEXT("Grafik: Raytracing %s (HW=%d, LightingMode=%d, RT-Hardware=%s)"),
			*RayTracingLabel(L), Hardware, LightingMode, bSupported ? TEXT("ja") : TEXT("nein"));
	}

	void SetFrameLimitValue(int32 Value, const TCHAR* Source)
	{
		const int32 Limit = (Value > 0) ? Value : 0;
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
		{
			Var->Set(static_cast<float>(Limit), ECVF_SetByCode);
			UE_LOG(LogTemp, Log, TEXT("Grafik: FPS-Limit %d (Quelle: %s; t.MaxFPS=%.0f)"), Limit, Source, Var->GetFloat());
		}
	}

	void ApplyFrameLimit()
	{
		SetFrameLimitValue(ClampFpsLimit(G_BFSettings.FpsLimit), TEXT("Einstellungen"));
	}

	void ApplyTsrStage(int32 Stage)
	{
		const int32 S = ClampTsrStage(Stage);
		SetCVarValue(TEXT("r.ScreenPercentage"), TsrScreenPercentage(S));
		UE_LOG(LogTemp, Log, TEXT("Grafik: TSR-Stufe %s (r.ScreenPercentage=%.0f)"), *TsrLabel(S), TsrScreenPercentage(S));
	}

	void ApplyResolution(int32 Index)
	{
		const int32 Res = ResolveResolution(Index);
		const FIntPoint Size = ResolutionSize(Res);
		const FIntPoint Desktop = DesktopSize();
		// Bildschirmgroesse -> randloses Vollbild wie bisher; sonst exklusives
		// Vollbild in der gewaehlten Groesse.
		const bool bDesktop = (Size == Desktop);
		const EWindowMode::Type Mode = bDesktop ? EWindowMode::WindowedFullscreen : EWindowMode::Fullscreen;
		// Engine-eigener Weg (SetWithCurrentPriority): ueberschreibt auch ein beim
		// Start gesetztes r.SetRes hoeherer Prioritaet.
		FSystemResolution::RequestResolutionChange(Size.X, Size.Y, Mode);
		// Sinks sofort auswerten, damit Fenster und GSystemResolution noch in
		// diesem Frame umgestellt sind (wie GameUserSettings es auch tut).
		IConsoleManager::Get().CallAllConsoleVariableSinks();
		UE_LOG(LogTemp, Log, TEXT("Grafik: Auflösung %s -> %dx%d%s (Desktop %dx%d, jetzt %dx%d, Fenstermodus %d)"),
			*ResolutionLabel(Res), Size.X, Size.Y, bDesktop ? TEXT("wf") : TEXT("f"), Desktop.X, Desktop.Y,
			GSystemResolution.ResX, GSystemResolution.ResY, static_cast<int32>(GSystemResolution.WindowMode));
	}

	void ApplyAtStartup()
	{
		const FString Cmd = FCommandLine::Get();
		// Ohne Renderer (z. B. -nullrhi, Commandlets) kein Aufloesungswechsel; das
		// FPS-Limit gilt dort aber weiter (der Netzmesslauf braucht es, P10j).
		const bool bHeadless = !FApp::CanEverRender() || FParse::Param(*Cmd, TEXT("nullrhi"));
		const bool bAutoShot = FParse::Param(*Cmd, TEXT("autoshot"));

		// FPS-Limit: -MaxFPS=<n> > -autoshot (unbegrenzt) > Einstellung.
		float CliFps = 0.f;
		if (FParse::Value(*Cmd, TEXT("MaxFPS="), CliFps))
		{
			const int32 Limit = (FMath::IsFinite(CliFps) && CliFps > 0.f) ? FMath::Clamp(FMath::RoundToInt(CliFps), 15, 1000) : 0;
			SetFrameLimitValue(Limit, TEXT("-MaxFPS"));
		}
		else if (bAutoShot)
		{
			SetFrameLimitValue(0, TEXT("-autoshot"));
		}
		else
		{
			ApplyFrameLimit();
		}
		if (bHeadless) return;

		// Aufloesung und TSR: Mess- und Bildlaeufe geben das auf der
		// Kommandozeile vor (-ResX=/-ResY=, r.ScreenPercentage in -ExecCmds).
		if (!bAutoShot && !CommandLineHasResolution(Cmd))
		{
			ApplyResolution(G_BFSettings.ScreenRes);
		}
		if (!bAutoShot && !Cmd.Contains(TEXT("ScreenPercentage"), ESearchCase::IgnoreCase))
		{
			ApplyTsrStage(G_BFSettings.TsrStage);
		}
		// L8: Raytracing-Stufe. -autoshot sieht immer AUS (G6-Baseline),
		// -bf.RT=<0..3> ueberschreibt die gespeicherte Wahl fuer diesen Lauf.
		int32 RtLevel = G_BFSettings.RayTracing;
		int32 CliRt = -1;
		if (FParse::Value(*Cmd, TEXT("bf.RT="), CliRt)) RtLevel = CliRt;
		ApplyRayTracing(bAutoShot ? 0 : RtLevel);
	}

	void ApplySaved(UWorld* World)
	{
		if (!FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi"))) return;
		ApplyFrameLimit();
		ApplyTsrStage(G_BFSettings.TsrStage);
		ApplyRayTracing(G_BFSettings.RayTracing);
		ApplyResolution(G_BFSettings.ScreenRes);
		// Detailstufe: Rasenhalme neu aufbauen (Niedrig = aus, Mittel = weniger).
		BFGrass::Rebuild(World);
	}

	FString ActiveSummary()
	{
		float MaxFps = 0.f;
		float ScreenPercentage = 0.f;
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))) MaxFps = Var->GetFloat();
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) ScreenPercentage = Var->GetFloat();
		const TCHAR* FeatureLevel = TEXT("?");
		switch (GMaxRHIFeatureLevel)
		{
		case ERHIFeatureLevel::SM5: FeatureLevel = TEXT("SM5"); break;
		case ERHIFeatureLevel::SM6: FeatureLevel = TEXT("SM6"); break;
		default: break;
		}
		int32 Hwrt = 0;
		int32 LightingMode = 0;
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"))) Hwrt = Var->GetInt();
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing.LightingMode"))) LightingMode = Var->GetInt();
		return FString::Printf(TEXT("MaxFPS=%.0f ScreenPercentage=%.0f Res=%dx%d Mode=%d Detail=%d RHI=%s FL=%s HWRT=%d LM=%d"),
			MaxFps, ScreenPercentage, GSystemResolution.ResX, GSystemResolution.ResY,
			static_cast<int32>(GSystemResolution.WindowMode), ClampDetail(G_BFSettings.DetailLevel),
			GDynamicRHI ? GDynamicRHI->GetName() : TEXT("?"), FeatureLevel, Hwrt, LightingMode);
	}
}
