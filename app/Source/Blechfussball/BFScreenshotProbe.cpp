#include "BFScreenshotProbe.h"
#include "BFPlayerController.h"
#include "BFGameState.h"
#include "BFCarActor.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

bool BFScreenshotProbe::IsRequested()
{
	return FParse::Param(FCommandLine::Get(), TEXT("autoshot"));
}

void BFScreenshotProbe::Begin(ABFPlayerController* PC)
{
	if (!PC || bActive) return;
	bActive = true;
	bFinished = false;
	bDriving = false;
	State = EState::Idle;
	StateTime = 0.f;
	FrameTimes.Reset();
	const FString ShotDir = FPaths::ProjectSavedDir() / TEXT("Screenshots");
	IFileManager::Get().MakeDirectory(*ShotDir, true);
	KickoffPath = ShotDir / TEXT("BF_autoshot_kickoff.png");
	DrivePath = ShotDir / TEXT("BF_autoshot_drive.png");
	// Alte Dateien entfernen, damit ein Veraltetes nicht als neuer Shot zaehlt.
	IFileManager::Get().Delete(*KickoffPath, false, true, false);
	IFileManager::Get().Delete(*DrivePath, false, true, false);
	// Normale Spiel-Initialisierung: freies Training (Modus 0, wie -autotrain).
	// Kein bf.ShowHitbox / kein Debug-Overlay: das Flag wird hier nicht gesetzt.
	PC->StartTraining();
	State = EState::WaitKickoff;
	StateTime = 0.f;
	UE_LOG(LogTemp, Log, TEXT("BF autoshot: Training gestartet, Kickoff-Aufnahme folgt"));
}

void BFScreenshotProbe::Tick(ABFPlayerController* PC, float DeltaSeconds)
{
	if (!bActive || !PC) return;
	// Wall-Clock pro Frame (Game-Thread-Tick): Basis fuer BF FPSAVG.
	FrameTimes.Add(FPlatformTime::Seconds());
	if (FrameTimes.Num() > 4096) FrameTimes.RemoveAt(0);

	switch (State)
	{
	case EState::WaitKickoff:
	{
		StateTime += DeltaSeconds;
		ABFGameState* GS = PC->GetWorld() ? PC->GetWorld()->GetGameState<ABFGameState>() : nullptr;
		// Training laeuft sofort in Playing (kein Countdown); 1 s warten,
		// damit die Verfolgungskamera hinter dem Auto zur Ruhe kommt.
		if (StateTime >= 1.0f && PC->LocalCar() != nullptr && GS && GS->MatchState >= 2)
			Capture(PC, KickoffPath, EState::WaitKickoffFile);
		break;
	}
	case EState::WaitKickoffFile:
	case EState::WaitDriveFile:
	{
		StateTime += DeltaSeconds;
		const bool bKickoff = State == EState::WaitKickoffFile;
		if (FileReady(PendingPath))
		{
			// BF SHOT muss ein absoluter, oeffenbarer Pfad sein: ProjectSavedDir
			// liefert hier einen relativ zu Engine\Binaries\Win64 gewurzelten
			// Pfad (mit Leerzeichen), der von tools\visshot.ps1 nicht
			// aufgeloest werden koennte.
			const FString Absolute = IFileManager::Get().ConvertToAbsolutePathForExternalAppForWrite(*PendingPath);
			UE_LOG(LogTemp, Log, TEXT("BF SHOT %s"), *(!Absolute.IsEmpty() ? Absolute : PendingPath));
			OnCaptureReady(PC, bKickoff);
		}
		else if (StateTime > 15.f)
		{
			UE_LOG(LogTemp, Warning, TEXT("BF autoshot: %s nach 15 s nicht bereit, fahre fort"), *PendingPath);
			OnCaptureReady(PC, bKickoff);
		}
		break;
	}
	case EState::Driving:
		StateTime += DeltaSeconds;
		// Erst ab 1 s (Auto rollt sicher); reine Anzeigemessung.
		if (const ABFCarActor* Car = PC->LocalCar(); Car && StateTime >= 1.0f)
		{
			const FVector Pos = Car->GetActorLocation();
			if (bMotionHasLast && Car->SimVel.Size() > 300.f)
			{
				const double Step = (Pos - MotionLastPos).Size();
				++MotionFrames;
				if (Step < 0.01) ++MotionStill;
				MotionMaxStep = FMath::Max(MotionMaxStep, Step);
			}
			MotionLastPos = Pos;
			bMotionHasLast = true;
		}
		if (StateTime >= 5.0f)
		{
			bDriving = false;
			UE_LOG(LogTemp, Log, TEXT("BF MOTION Bilder=%d still=%.1f%% maxSchritt=%.2f"), MotionFrames,
				MotionFrames > 0 ? 100.0 * MotionStill / MotionFrames : 0.0, MotionMaxStep);
			Capture(PC, DrivePath, EState::WaitDriveFile);
		}
		break;
	case EState::WaitFpsFrames:
		if (FrameTimes.Num() >= 121) Finish(PC);
		break;
	default:
		break;
	}
}

void BFScreenshotProbe::Capture(ABFPlayerController* PC, const FString& Path, EState WaitState)
{
	if (!PC) return;
	const FString Dir = FPaths::GetPath(Path);
	if (!Dir.IsEmpty()) IFileManager::Get().MakeDirectory(*Dir, true);
	IFileManager::Get().Delete(*Path, false, true, false);
	// 5.9-API wie die bestehende --screenshot-Sonde (FScreenshotRequest,
	// deklariert in UnrealClient.h; FGameScreenshotCapturer /
	// SharedScreenCaptureHandler liegen in dieser Launcher-Installation
	// nicht vor): PNG, kein Dateinamen-Suffix.
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	PendingPath = Path;
	StateTime = 0.f;
	State = WaitState;
	UE_LOG(LogTemp, Log, TEXT("BF autoshot: Screenshot angefragt: %s"), *Path);
}

bool BFScreenshotProbe::FileReady(const FString& Path) const
{
	return !Path.IsEmpty() && IFileManager::Get().FileSize(*Path) > 0;
}

void BFScreenshotProbe::OnCaptureReady(ABFPlayerController* PC, bool bKickoff)
{
	if (bKickoff)
	{
		// Kickoff-Bild steht: jetzt ca. 5 s geradeaus fahren (PollInput
		// liefert Throttle/Pitch, solange IsDriving() wahr ist).
		bDriving = true;
		StateTime = 0.f;
		State = EState::Driving;
	}
	else
	{
		bDriving = false;
		// FPSAVG muss aus mindestens den letzten 120 Frames kommen.
		if (FrameTimes.Num() >= 121)
			Finish(PC);
		else
		{
			StateTime = 0.f;
			State = EState::WaitFpsFrames;
		}
	}
}

void BFScreenshotProbe::Finish(ABFPlayerController* PC)
{
	if (bFinished) return;
	bFinished = true;
	State = EState::Done;
	bDriving = false;
	double Fps = 0.0;
	if (FrameTimes.Num() >= 2)
	{
		// Letzte 121 Zeitstempel = 120 Intervalle, Wall-Clock.
		int32 Start = FrameTimes.Num() - 121;
		if (Start < 0) Start = 0;
		const double Duration = FrameTimes.Last() - FrameTimes[Start];
		const int32 Intervals = (FrameTimes.Num() - 1) - Start;
		if (Duration > 0.0 && Intervals > 0)
			Fps = (double)Intervals / Duration;
	}
	UE_LOG(LogTemp, Log, TEXT("BF FPSAVG %.2f"), Fps);
	if (PC) FPlatformMisc::RequestExit(false);
}
