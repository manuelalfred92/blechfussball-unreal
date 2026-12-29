#pragma once
#include "CoreMinimal.h"

class ABFPlayerController; class ABFGaragePreview;

// G0-Grafik-Ausgangsmessung: -autoshot-Sonde.
// Nur aktiv mit dem Kommandozeilen-Flag -autoshot; ohne das Flag wird sie
// nie initialisiert und Tick() ist ein No-Op. Startet das normale Spiel ueber
// StartOfflineTraining (Training, Modus 0 wie -autotrain), behaelt die
// Standard-Verfolgungskamera hinter dem Auto und speichert zwei PNGs in
// Saved\Screenshots:
//   1) Kickoff-Ansicht (nach Kamera-Settle, Auto noch in der Kickoff-Position)
//   2) nach ca. 5 s Fahrzeit (scriptgesteuerte Geradeaus-Fahrt wie die
//      erste SelfTest-Phase: Throttle=1, Pitch=1)
// Danach exakt eine "BF FPSAVG <Zahl>"-Zeile (Wall-Clock ueber die letzten
// mindestens 120 Frames) und eine "BF SHOT <Pfad>"-Zeile je gespeichertem
// Bild, anschliessend FPlatformMisc::RequestExit(false) wie bei -autotrain.
// Keine Aenderung an Physik, Protokoll oder Sichtskalierungen.
class BFScreenshotProbe
{
public:
	static bool IsRequested();

	void Begin(ABFPlayerController* PC);
	void Tick(ABFPlayerController* PC, float DeltaSeconds);

	bool IsActive() const { return bActive; }
	bool IsDriving() const { return bDriving; }
	bool IsDone() const { return bFinished; }

private:
	enum class EState
	{
		Idle,
		WaitKickoff,
		WaitKickoffFile,
		Driving,
		WaitDriveFile,
		WaitFpsFrames,
		Done
	};

	void Capture(ABFPlayerController* PC, const FString& Path, EState WaitState);
	bool FileReady(const FString& Path) const;
	void OnCaptureReady(ABFPlayerController* PC, bool bKickoff);
	void Finish(ABFPlayerController* PC);

	bool bActive = false;
	bool bFinished = false;
	bool bDriving = false;
	EState State = EState::Idle;
	float StateTime = 0.f;
	TArray<double> FrameTimes;
	// Bewegungsmessung der Fahrtphase (BF MOTION): Anteil der Bilder, in denen
	// das sichtbare Auto trotz Fahrt stillsteht.
	FVector MotionLastPos = FVector::ZeroVector;
	bool bMotionHasLast = false;
	int32 MotionFrames = 0;
	int32 MotionStill = 0;
	double MotionMaxStep = 0.0;
	FString KickoffPath;
	FString DrivePath;
	FString PendingPath;
	// -bf.ShotGarage: Sichtpruefung aller Katalogautos ueber die Garage-Vorschau.
	bool TickGarage(ABFPlayerController* PC, float DeltaSeconds);
	TWeakObjectPtr<ABFGaragePreview> GarageActor;
	int32 GarageStep = -1;
	float GarageTime = 0.f;
};
