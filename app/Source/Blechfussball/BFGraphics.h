#pragma once
#include "CoreMinimal.h"

class UWorld;

// L2: Grafikmenue (Einstellungen -> Grafik). Aufloesung, FPS-Limit, TSR-Stufe
// und Detailstufe; gespeichert in BFSettings, angewendet beim Start und beim
// Speichern (ohne Neustart, wo es geht). Physik, Netz und Protokoll bleiben
// unberuehrt.
namespace BFGraphics
{
	constexpr int32 ResolutionAuto = -1;   // gespeichert: automatisch = Desktop
	constexpr int32 ResolutionCount = 3;   // 0 = 1080p, 1 = 1440p, 2 = 4K
	constexpr int32 TsrStageCount = 3;     // 0 = Qualitaet, 1 = Ausgewogen, 2 = Leistung
	constexpr int32 DetailCount = 3;       // 0 = Niedrig, 1 = Mittel, 2 = Hoch
	constexpr int32 FpsLimitCount = 4;     // 60, 100, 120, 240
	constexpr int32 DefaultFpsLimit = 120;
	constexpr int32 DefaultDetailLevel = 2; // Hoch = bisherige Optik

	// Gespeicherte Werte pruefen (ungueltig -> Standard).
	int32 ClampStoredResolution(int32 Value); // -1 (automatisch) oder 0..2
	int32 ClampTsrStage(int32 Value);         // 0..2 (sonst 0 = Qualitaet)
	int32 ClampDetail(int32 Value);           // 0..2 (sonst 2 = Hoch)
	int32 ClampFpsLimit(int32 Value);         // 60/100/120/240 (sonst 120)

	// Erlaubte FPS-Limits (Obergrenze der Bildrate).
	int32 FpsLimitAt(int32 Index);
	int32 NextFpsLimit(int32 Current); // naechster Wert in der Liste (zyklisch)

	// Aufloesung in Pixeln: 0 = 1920x1080, 1 = 2560x1440, 2 = 3840x2160.
	FIntPoint ResolutionSize(int32 Index);
	// Renderanteil der TSR-Stufe in Prozent: 100, 67, 50 (r.ScreenPercentage).
	float TsrScreenPercentage(int32 Stage);
	// Automatische Aufloesung: groesste der drei, die in den Bildschirm passt.
	int32 DefaultResolutionForDesktop(int32 Width, int32 Height);
	int32 DefaultResolutionIndex();          // Desktop des Hauptbildschirms
	int32 ResolveResolution(int32 Stored);   // -1 -> DefaultResolutionIndex, sonst geklemmt
	FString ResolutionLabel(int32 Index);    // "1080p", "1440p", "4K"
	FString TsrLabel(int32 Stage);           // "Qualität (100 %)" ...
	FString DetailLabel(int32 Level);        // "Niedrig", "Mittel", "Hoch"

	// L8: Raytracing in vier Stufen: 0 = AUS, 1 = Niedrig, 2 = Mittel, 3 = Hoch.
	constexpr int32 RayTracingCount = 4;
	int32 ClampRayTracing(int32 Value);      // 0..3 (sonst 0 = AUS)
	int32 NextRayTracing(int32 Current);     // AUS -> Niedrig -> Mittel -> Hoch -> AUS
	FString RayTracingLabel(int32 Level);    // "AUS", "Niedrig", "Mittel", "Hoch"
	// Hardware-Raytracing verfuegbar (GPU kann RT, r.RayTracing im Projekt an)?
	bool IsRayTracingSupported();
	// Setzt Lumen-Hardware-Raytracing und Beleuchtungsmodus der Treffer:
	// AUS = kein Hardware-RT (Lumen rechnet in Software); Niedrig = Hardware-RT,
	// Beleuchtung aus dem Surface Cache (LightingMode 0); Mittel = Treffer-
	// beleuchtung fuer Spiegelungen (LightingMode 2); Hoch = volle Treffer-
	// beleuchtung fuer indirektes Licht und Spiegelungen inkl. Schattenstrahlen
	// (LightingMode 1). Ohne RT-Hardware bleibt es bei AUS.
	void ApplyRayTracing(int32 Level);

	// t.MaxFPS setzen (0 = unbegrenzt); Log mit Quelle.
	void SetFrameLimitValue(int32 Value, const TCHAR* Source);
	// Aus G_BFSettings.FpsLimit (Grafikmenue).
	void ApplyFrameLimit();
	// r.ScreenPercentage auf 100/67/50 setzen.
	void ApplyTsrStage(int32 Stage);
	// r.SetRes: entspricht die Wahl dem Desktop -> randloses Vollbild (wf),
	// sonst exklusives Vollbild (f) in der gewaehlten Groesse.
	void ApplyResolution(int32 Index);

	// Beim Start des lokalen Controllers; die Kommandozeile hat Vorrang:
	// -MaxFPS=<n> > -autoshot (unbegrenzt) > Einstellung;
	// -ResX=/-ResY= schlagen die Aufloesung, -autoshot oder r.ScreenPercentage
	// in der Kommandozeile schlagen die TSR-Stufe. Ohne Renderer (-nullrhi)
	// wird nichts gesetzt.
	void ApplyAtStartup();
	// Nach "Speichern und zurueck" im Grafikmenue: alles sofort anwenden,
	// Rasenhalme ggf. neu bauen (World fuer den Aufbau, darf null sein).
	void ApplySaved(UWorld* World);
	// Kurzbeschreibung der gerade wirksamen Werte fuer die Probe-Datei
	// (Shipping schreibt kein Log): "MaxFPS=.. ScreenPercentage=.. Res=WxH Mode=N Detail=L".
	FString ActiveSummary();
}
