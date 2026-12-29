#include "BFScreenshotProbe.h"
#include "BFPlayerController.h"
#include "BFGameState.h"
#include "BFGameMode.h"
#include "BFConfig.h"
#include "BFCarActor.h"
#include "BFCarCatalog.h"
#include "BFGaragePreview.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// P15b: -bf.ShotWall=1..4 haelt Auto und Ball fuer das erste Bild an der Wand
// (1 = Seitenwand tief, 2 = Seitenwand hoch, 3 = Ecke, 4 = Stirnwand,
// 5/6 = Seitenwand senkrecht hoch/runter). -bf.ShotCarCam: Autokamera.
static void PlaceWallShot(ABFPlayerController* PC)
{
	int32 Pose = 0;
	if (!FParse::Value(FCommandLine::Get(), TEXT("bf.ShotWall="), Pose) || Pose < 1) return;
	ABFGameMode* GM = PC->BFGameMode();
	if (!GM) return;
	const float WallX = BFConfig::FieldHalfLength - 17.f, WallY = BFConfig::FieldHalfWidth - 17.f;
	FVector Pos(0.f, WallY, 330.f), Up(0.f, -1.f, 0.f), Along(1.f, 0.f, 0.f);
	if (Pose == 2) Pos.Z = 1100.f;
	if (Pose == 3)
	{
		// Mitte der 45-Grad-Ebene (|X|+|Y| = CornerSum), 17 uu davor.
		Pos = FVector(BFConfig::FieldHalfLength - BFConfig::CornerCut * 0.5f - 12.f, BFConfig::FieldHalfWidth - BFConfig::CornerCut * 0.5f - 12.f, 700.f);
		Up = FVector(-0.70710678f, -0.70710678f, 0.f);
		Along = FVector(0.70710678f, -0.70710678f, 0.f);
	}
	if (Pose == 4) { Pos = FVector(WallX, 1700.f, 700.f); Up = FVector(-1.f, 0.f, 0.f); Along = FVector(0.f, -1.f, 0.f); }
	if (Pose >= 5) Pos.Z = 1000.f;
	if (FParse::Param(FCommandLine::Get(), TEXT("bf.ShotCarCam"))) PC->bBallCam = false;
	const FVector Fwd = Pose >= 5 ? FVector(0.f, 0.f, Pose == 5 ? 1.f : -1.f) : (Along + FVector(0.f, 0.f, 0.6f)).GetSafeNormal();
	const FQuat Rot = FRotationMatrix::MakeFromXZ(Fwd, Up).ToQuat();
	// 7 = am Boden vor dem Pfosten des +X-Tors (Uebergang Rampe/Pfosten),
	// Ball aus dem Bild.
	// 8 = am Boden am Rand der Toroeffnung, direkt vor dem Pfosten.
	if (Pose == 8)
	{
		const FVector EdgePos(BFConfig::FieldHalfLength - 170.f, BFConfig::GoalHalfWidth - 40.f, 17.f);
		GM->DebugPlaceForShot(FMath::Max(0, GM->SlotForController(PC)), EdgePos, FQuat::Identity, FVector(0.f, -2500.f, 93.f));
		return;
	}
	if (Pose == 7)
	{
		const FVector PostPos(BFConfig::FieldHalfLength - 1000.f, BFConfig::GoalHalfWidth + 250.f, 17.f);
		GM->DebugPlaceForShot(FMath::Max(0, GM->SlotForController(PC)), PostPos, FQuat::Identity, FVector(0.f, -2500.f, 93.f));
		return;
	}
	// 9/10 = laengs an der Seitenwand (tief/hoch), Ball in der Feldmitte.
	if (Pose == 9 || Pose == 10)
	{
		const FVector SidePos(0.f, WallY, Pose == 9 ? 330.f : 1000.f);
		GM->DebugPlaceForShot(FMath::Max(0, GM->SlotForController(PC)), SidePos, FRotationMatrix::MakeFromXZ(Along, Up).ToQuat(), FVector(1200.f, 0.f, 93.f));
		return;
	}
	GM->DebugPlaceForShot(FMath::Max(0, GM->SlotForController(PC)), Pos, Rot, Pos + Fwd * 230.f + Up * 100.f);
}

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

// -bf.ShotGarage: jedes Modell in beiden Teamfarben, vorn und hinten, nach
// Saved/Screenshots/Garage/<Modell>_<Team>_<v|h>.png; danach Ende.
bool BFScreenshotProbe::TickGarage(ABFPlayerController* PC, float DeltaSeconds)
{
	static const bool bWanted = FParse::Param(FCommandLine::Get(), TEXT("bf.ShotGarage"));
	if (!bWanted || bFinished) return false;
	UWorld* World = PC->GetWorld();
	if (!World) return true;
	if (!GarageActor.IsValid())
	{
		GarageActor = World->SpawnActor<ABFGaragePreview>(ABFGaragePreview::StaticClass(), FVector(0.f, 0.f, -30000.f), FRotator::ZeroRotator);
		GarageStep = -1;
		GarageTime = 1000.f;
	}
	ABFGaragePreview* Garage = GarageActor.Get();
	if (!Garage) return true;
	GarageTime += DeltaSeconds;
	// Erstes Bild laenger: Shader und Texturen muessen bereit sein.
	if (GarageStep >= 0 && GarageTime < (GarageStep == 0 ? 12.f : 1.0f)) return true;
	if (GarageStep >= 0)
	{
		Garage->ExportPreview(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/Garage")),
			FString::Printf(TEXT("%d_%s_%s.png"), GarageStep / 4, (GarageStep / 2) % 2 ? TEXT("orange") : TEXT("blue"), GarageStep % 2 ? TEXT("h") : TEXT("v")));
	}
	if (++GarageStep >= BFCarModelCount * 4)
	{
		UE_LOG(LogTemp, Log, TEXT("BF GARAGE %d Bilder"), GarageStep);
		bFinished = true;
		State = EState::Done;
		FPlatformMisc::RequestExit(false);
		return true;
	}
	Garage->SetPreviewPose(GarageStep / 4, (GarageStep / 2) % 2, GarageStep % 2 ? 160.f : -10.f);
	GarageTime = 0.f;
	return true;
}

void BFScreenshotProbe::Tick(ABFPlayerController* PC, float DeltaSeconds)
{
	if (!bActive || !PC) return;
	if (TickGarage(PC, DeltaSeconds)) return;
	// Wall-Clock pro Frame (Game-Thread-Tick): Basis fuer BF FPSAVG.
	FrameTimes.Add(FPlatformTime::Seconds());
	if (FrameTimes.Num() > 4096) FrameTimes.RemoveAt(0);

	switch (State)
	{
	case EState::WaitKickoff:
	{
		StateTime += DeltaSeconds;
		PlaceWallShot(PC);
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
		if (bKickoff) PlaceWallShot(PC);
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
