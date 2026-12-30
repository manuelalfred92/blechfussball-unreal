#include "BFPlayerController.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "BFCarCatalog.h"
#include "BFGameInstance.h"
#include "Components/BFAudioComponent.h"
#include "BFSim.h"
#include "BFGameMode.h"
#include "BFGameState.h"
#include "BFPlayerState.h"
#include "BFCarActor.h"
#include "BFBallActor.h"
#include "BFCameraPawn.h"
#include "GameFramework/DefaultPawn.h"
#include "BFMenuWidget.h"
#include "BFBFHudWidget.h"
#include "BFAudio.h"
#include "BFSettings.h"
#include "BFConfig.h"
#include "BFInputMapping.h"
#include "BFDebug.h"
#include "BFGraphics.h"
#include "BFProfile.h"
#include "BFArena.h"
#include "GameFramework/PlayerInput.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <windows.h>
#endif

static const FString MenuMap = TEXT("/Game/Maps/Main");

ABFPlayerController::ABFPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	AudioComponent = CreateDefaultSubobject<UBFAudioComponent>(TEXT("AudioComponent"));
}

static void AppendProbeLine(const FString& Line)
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("bf_client_probe.txt");
	FString Existing;
	FFileHelper::LoadFileToString(Existing, *Path);
	Existing += Line + LINE_TERMINATOR;
	FFileHelper::SaveStringToFile(Existing, *Path);
}

// Entfernt umschliessende Anfuehrungszeichen aus einem Pfad-Token.
static FString UnquoteToken(FString Token)
{
	Token = Token.TrimStartAndEnd();
	if (Token.StartsWith(TEXT("\"")) && Token.EndsWith(TEXT("\"")) && Token.Len() >= 2)
		Token = Token.Mid(1, Token.Len() - 2);
	return Token;
}

// Sucht "--<Flag> <file>" / "--<Flag>=<file>" in der Kommandozeile.
// Gibt false zurueck, wenn kein solches Argument vorhanden ist.
static bool ExtractDoubleDashFlag(const FString& Cmd, const FString& Flag, FString& OutPath)
{
	int32 SearchFrom = 0;
	while (true)
	{
		const int32 Pos = Cmd.Find(Flag, ESearchCase::IgnoreCase, ESearchDir::FromStart, SearchFrom);
		if (Pos == INDEX_NONE) return false;
		// Nur Token-Grenze: vorher darf kein Buchstaben/Ziffer stehen, danach
		// muss ein Leerzeichen, '=' oder das Zeilenende folgen.
		const bool bPrefixOk = Pos == 0 || !FChar::IsAlnum(Cmd[Pos - 1]);
		const int32 After = Pos + Flag.Len();
		const bool bSuffixOk = After >= Cmd.Len() || Cmd[After] == TEXT(' ') || Cmd[After] == TEXT('\t') || Cmd[After] == TEXT('=');
		if (bPrefixOk && bSuffixOk)
		{
			if (After < Cmd.Len() && Cmd[After] == TEXT('='))
			{
				int32 End = After + 1;
				while (End < Cmd.Len() && Cmd[End] != TEXT(' ') && Cmd[End] != TEXT('\t')) ++End;
				OutPath = UnquoteToken(Cmd.Mid(After + 1, End - (After + 1)));
				return !OutPath.IsEmpty();
			}
			// Naechstes Token nach dem Leerraum.
			int32 Start = After;
			while (Start < Cmd.Len() && (Cmd[Start] == TEXT(' ') || Cmd[Start] == TEXT('\t'))) ++Start;
			if (Start >= Cmd.Len()) return false;
			if (Cmd[Start] == TEXT('-')) return false; // weiteres Flag, kein Pfad
			int32 End = Start;
			if (Cmd[End] == TEXT('\"'))
			{
				++End;
				while (End < Cmd.Len() && Cmd[End] != TEXT('\"')) ++End;
				OutPath = UnquoteToken(Cmd.Mid(Start, (End < Cmd.Len() ? End + 1 : End) - Start));
			}
			else
			{
				while (End < Cmd.Len() && Cmd[End] != TEXT(' ') && Cmd[End] != TEXT('\t')) ++End;
				OutPath = Cmd.Mid(Start, End - Start);
			}
			return !OutPath.IsEmpty();
		}
		SearchFrom = Pos + 1;
	}
}

void ABFPlayerController::ParseScreenshotCommandLine()
{
	// Vorrang: UBFGameInstance::Init() hat --screenshot schon vor der
	// Kartenwahl aus der Kommandozeile entfernt und den Pfad global gesetzt.
	if (G_BFScreenshotRequested && !G_BFScreenshotPath.IsEmpty())
	{
		bScreenshot = true;
		bScreenshotExit = true;
		ScreenshotPath = G_BFScreenshotPath;
		if (!ScreenshotPath.EndsWith(TEXT(".png"), ESearchCase::IgnoreCase)) ScreenshotPath += TEXT(".png");
		IFileManager::Get().Delete(*ScreenshotPath, false, true, false);
		UE_LOG(LogTemp, Log, TEXT("Screenshot-Modus (global): %s"), *ScreenshotPath);
		return;
	}
	FString DoubleDashPath;
	if (ExtractDoubleDashFlag(FCommandLine::Get(), TEXT("--screenshot"), DoubleDashPath))
	{
		bScreenshot = true;
		bScreenshotExit = true;
		ScreenshotPath = DoubleDashPath;
		if (!ScreenshotPath.EndsWith(TEXT(".png"), ESearchCase::IgnoreCase)) ScreenshotPath += TEXT(".png");
		// Alte Datei entfernen, damit ein Veraltetes nicht als Erfolg zaehlt.
		IFileManager::Get().Delete(*ScreenshotPath, false, true, false);
		UE_LOG(LogTemp, Log, TEXT("Screenshot-Modus: %s"), *ScreenshotPath);
		return;
	}
	// Legacy-Form: -screenshot -ScreenshotPath=<file> (kein automatischer Exit).
	bScreenshot = FParse::Param(FCommandLine::Get(), TEXT("screenshot"));
	if (FParse::Value(FCommandLine::Get(), TEXT("ScreenshotPath="), ScreenshotPath))
	{
		if (!ScreenshotPath.EndsWith(TEXT(".png"), ESearchCase::IgnoreCase)) ScreenshotPath += TEXT(".png");
	}
	else if (bScreenshot) ScreenshotPath = FPaths::ProjectSavedDir() / TEXT("screenshot.png");
}

void ABFPlayerController::ParseSelfTestCommandLine()
{
	// Vorrang: UBFGameInstance::Init() hat --self-test schon vor der
	// Kartenwahl aus der Kommandozeile entfernt und den Pfad global gesetzt.
	if (G_BFSelfTestRequested && !G_BFSelfTestPath.IsEmpty())
	{
		bSelfTest = true;
		bSelfTestExit = true;
		SelfTestPath = G_BFSelfTestPath;
		if (!SelfTestPath.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase)) SelfTestPath += TEXT(".json");
		IFileManager::Get().Delete(*SelfTestPath, false, true, false);
		UE_LOG(LogTemp, Log, TEXT("SelfTest-Modus (global): %s"), *SelfTestPath);
		return;
	}
	FString DoubleDashPath;
	if (ExtractDoubleDashFlag(FCommandLine::Get(), TEXT("--self-test"), DoubleDashPath))
	{
		bSelfTest = true;
		bSelfTestExit = true;
		SelfTestPath = DoubleDashPath;
		if (!SelfTestPath.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase)) SelfTestPath += TEXT(".json");
		IFileManager::Get().Delete(*SelfTestPath, false, true, false);
		UE_LOG(LogTemp, Log, TEXT("SelfTest-Modus: %s"), *SelfTestPath);
		return;
	}
	// Legacy-Form: -self-test -SelfTestPath=<file>
	if (FParse::Param(FCommandLine::Get(), TEXT("self-test")) || FParse::Param(FCommandLine::Get(), TEXT("SelfTest")))
	{
		bSelfTest = true;
		bSelfTestExit = true;
		if (!FParse::Value(FCommandLine::Get(), TEXT("SelfTestPath="), SelfTestPath))
			SelfTestPath = FPaths::ProjectSavedDir() / TEXT("selftest.json");
		if (!SelfTestPath.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase)) SelfTestPath += TEXT(".json");
		IFileManager::Get().Delete(*SelfTestPath, false, true, false);
	}
}

void ABFPlayerController::ApplyScreenshotWindowMode()
{
	if (bScreenshotWindowAdjusted) return;
	bScreenshotWindowAdjusted = true;
	// Der Game-Loop rendert/tickt in Unreal auch unfokussiert weiter, daher
	// muss hier nichts fuer das Weiterzeichnen getan werden.
#if PLATFORM_WINDOWS
	// Unter Windows Fenster ohne Fokus hinter andere Fenster senken.
	// Auf macOS/Linux nicht senken: ein gesenkes Fenster hoert dort auf zu zeichnen.
	if (const TSharedPtr<SWindow> Window = FSlateApplication::Get().GetActiveTopLevelWindow())
	{
		if (const TSharedPtr<FGenericWindow> Native = Window->GetNativeWindow())
		{
			if (void* const OSHandle = Native->GetOSWindowHandle())
			{
				HWND HWnd = static_cast<HWND>(OSHandle);
				::ShowWindow(HWnd, SW_SHOWNOACTIVATE);
				::SetWindowPos(HWnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			}
		}
	}
#endif
}

bool ABFPlayerController::ScreenshotFileReady() const
{
	if (ScreenshotPath.IsEmpty()) return false;
	return IFileManager::Get().FileSize(*ScreenshotPath) > 0;
}

void ABFPlayerController::BeginPlay()
{
	Super::BeginPlay();
	// P12: Profil vor Settings laden (auch auf Clients, idempotent), damit
	// die Migration in Load() das aktive Profil kennt.
	BFApplyPhysicsProfileFromCommandLine();
	G_BFSettings.Load();
	CamDistance = G_BFSettings.CameraDistance;
	CamHeight = G_BFSettings.CameraHeight;
	CamFov = G_BFSettings.CameraFov;
	CamAngle = G_BFSettings.CameraAngle;
	EnsureClientArena();
	ApplyArenaLighting();

	// Kommandozeilen-Flags (auch nach ServerTravel erneut ausgewertet).
	// P8: -bf.ShowHitbox=1 explizit setzen (CVAR selbst auch per Exec).
	BFParseShowHitboxFromCommandLine();
	if (IsLocalController()) BFGraphics::ApplyAtStartup();
	ParseScreenshotCommandLine();
	if (bScreenshotExit) ApplyScreenshotWindowMode();
	ParseSelfTestCommandLine();
	if (bSelfTestExit) ApplyScreenshotWindowMode();
	if (FParse::Param(FCommandLine::Get(), TEXT("autobot")))
	{
		bAutoBot = true;
		FParse::Value(FCommandLine::Get(), TEXT("AutoBotFormat="), AutoFormat);
		FParse::Value(FCommandLine::Get(), TEXT("AutoBotDifficulty="), AutoDifficulty);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("autotrain")))
	{
		bAutoTrain = true;
		FParse::Value(FCommandLine::Get(), TEXT("AutoTrainMode="), AutoTrainMode);
	}
	if (BFScreenshotProbe::IsRequested()) bAutoShot = true;
	// Physik-Schalter wird zentral in ABFGameMode::BeginPlay ausgewertet.
	if (FParse::Param(FCommandLine::Get(), TEXT("netmatch"))) bNetMatch = true;
	if (FParse::Param(FCommandLine::Get(), TEXT("autohost")))
	{
		bAutoHost = true;
		FParse::Value(FCommandLine::Get(), TEXT("AutoHostPort="), AutoHostPort);
		FParse::Value(FCommandLine::Get(), TEXT("AutoHostPassword="), AutoHostPassword);
		FParse::Value(FCommandLine::Get(), TEXT("AutoHostFormat="), AutoFormat);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("autojoin")))
	{
		bAutoJoin = true;
		FParse::Value(FCommandLine::Get(), TEXT("AutoJoinAddress="), AutoJoinAddress);
		FParse::Value(FCommandLine::Get(), TEXT("AutoJoinPort="), AutoJoinPort);
		FParse::Value(FCommandLine::Get(), TEXT("AutoJoinPassword="), AutoJoinPassword);
		FParse::Value(FCommandLine::Get(), TEXT("AutoJoinProtocolVersion="), AutoJoinProtocolVersion);
	}

	BuildUI();

	// P11-6-Nachtrag: Das Engine-DefaultPawn (dunkle Kugel) bleibt nach dem Start
	// unbenutzt in der Welt und liegt sonst im Kamerabild (Fallback-Sphere-Quelle).
	// Auf dem Host/Server entfernen; die Zerstoerung wird an Clients repliziert.
	if (GetNetMode() != NM_Client)
	{
		if (APawn* LeftoverDefaultPawn = GetPawn(); LeftoverDefaultPawn && LeftoverDefaultPawn->IsA(ADefaultPawn::StaticClass())) LeftoverDefaultPawn->Destroy();
	}

	// Kamera-Pawn spawnen und als Ansicht setzen.
	if (IsLocalController() && GetWorld())
	{
		if (ABFCameraPawn* CamPawn = GetWorld()->SpawnActor<ABFCameraPawn>(ABFCameraPawn::StaticClass(), FTransform(FRotator(), FVector(0, 0, 1100))))
		{
			if (GetNetMode() != NM_Client) Possess(CamPawn);
			SetViewTargetWithBlend(CamPawn, 0.f);
		}
	}

	// Nach ServerTravel: Beitritts-Uebergabe aus den Globals auswerten.
	if (G_BFJoinPending && GetNetMode() == NM_Client)
	{
		G_BFJoinPending = false;
		bAutoJoin = true;
		AutoJoinPassword = G_BFJoinPassword;
		JoinElapsed = 0.f; // Tick sendet Server_JoinLobby nach kurzer Wartezeit
		if (MenuWidget) MenuWidget->SetStatus(TEXT("Verbinde ..."));
	}

	// Nach ServerTravel (plain): Host-Uebergabe aus den Globals auswerten.
	// FURL ignoriert "?port=" (nur host:port-Syntax), daher Listen() mit
	// programmatisch gesetztem Port aufrufen statt ?listen?port= im Travel.
	if (G_BFHostPending && IsLocalController() && GetWorld() && GetWorld()->GetNetDriver() == nullptr)
	{
		const FString Session = G_BFHostSession;
		const int32 Format = G_BFHostFormat;
		const FString Password = G_BFHostPassword;
		const int32 Port = G_BFHostPort;
		G_BFHostPending = false;
		FURL ListenURL(nullptr, *MenuMap, ETravelType::TRAVEL_Absolute);
		ListenURL.Port = Port;
		ListenURL.Op.Add(TEXT("listen"));
		if (GetWorld()->Listen(ListenURL))
		{
			UE_LOG(LogTemp, Log, TEXT("BFHost: Listen auf Port %d gestartet"), Port);
			if (auto* GM = GetWorld()->GetAuthGameMode<ABFGameMode>())
				GM->InitListeningLobby(Session, Format, Password, Port);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("BFHost: Listen auf Port %d fehlgeschlagen"), Port);
		}
		return;
	}

	if (GetNetMode() != NM_Standalone) return;

	// Standalone: Auto-Tests sofort starten.
	if (bAutoShot)
	{
		AutoShotProbe.Begin(this);
		AppendProbeLine(TEXT("START autoshot"));
	}
	else if (bSelfTest)
	{
		// Wie ein Spieler: Bot-Match starten, dann in Tick scriptgesteuert fahren.
		AutoFormat = 1;
		AutoDifficulty = 1;
		bSelfTestStarted = true;
		StartBotMatch();
		AppendProbeLine(TEXT("START selftest"));
	}
	else if (bAutoBot)
	{
		StartBotMatch();
		AppendProbeLine(TEXT("START autobot"));
		// L2: wirksame Grafikwerte auch im Shipping nachweisbar (kein Log dort).
		AppendProbeLine(FString::Printf(TEXT("GFX %s"), *BFGraphics::ActiveSummary()));
	}
	else if (bAutoTrain)
	{
		StartTraining();
		AppendProbeLine(TEXT("START autotrain"));
	}
	else if (bAutoHost)
	{
		// Host-Parameter uebergeben und als Listen-Server reisen.
		G_BFHostPending = true;
		G_BFHostSession = TEXT("Blechfussball Arena");
		G_BFHostFormat = FMath::Clamp(AutoFormat, 1, 4);
		G_BFHostPassword = AutoHostPassword;
		G_BFHostPort = AutoHostPort;
		// Plain travel: Listen() mit explizitem Port erfolgt in BeginPlay nach dem Travel.
		ClientTravel(MenuMap, ETravelType::TRAVEL_Absolute);
	}
	else if (bAutoJoin)
	{
		// Client: zum Host reisen (BeginPlay im Client löst den Beitritt aus).
		ClientTravel(FString::Printf(TEXT("%s:%d"), *AutoJoinAddress, AutoJoinPort), ETravelType::TRAVEL_Absolute);
	}
}

void ABFPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsLocalController()) return;

	// N3: Pad-Optik auf dem Client (GameMode::Tick laeuft dort nicht):
	// Pulsieren lokal, Leuchtzustand aus dem replizierten GameState.
	if (GetNetMode() == NM_Client && ClientPadVisuals.Num() > 0 && GetWorld())
	{
		BFArena::PulsePads(ClientPadVisuals, GetWorld()->GetTimeSeconds());
		if (ABFGameState* ClientGS = GetWorld()->GetGameState<ABFGameState>())
		{
			for (int32 i = 0; i < ClientPadVisuals.Num() && i < ClientGS->PadActive.Num(); ++i)
				BFArena::SetPadVisible(ClientPadVisuals[i], ClientGS->PadActive[i]);
		}
	}

	// --screenshot <file>: ca. 120 Frames zeichnen, dann speichern und beenden.
	if (bScreenshotExit)
	{
		if (!bScreenshotWindowAdjusted) ApplyScreenshotWindowMode();
		if (!bScreenshotRequested)
		{
			if (++ScreenshotFrames >= 120)
			{
				bScreenshotRequested = true;
				ScreenshotFramesSinceRequest = 0;
				DoScreenshotCapture();
			}
		}
		else if (++ScreenshotFramesSinceRequest > 0)
		{
			if (ScreenshotFileReady())
			{
				UE_LOG(LogTemp, Log, TEXT("Screenshot gespeichert, beende: %s"), *ScreenshotPath);
				FPlatformMisc::RequestExit(false);
				return;
			}
			if (ScreenshotFramesSinceRequest > 300)
			{
				UE_LOG(LogTemp, Warning, TEXT("Screenshot-Datei nach Wartezeit nicht bereit, beende trotzdem: %s"), *ScreenshotPath);
				FPlatformMisc::RequestExit(false);
				return;
			}
		}
	}

	// -autoshot (G0): Kickoff-/Fahrt-Screenshots + FPSAVG, dann RequestExit.
	if (bAutoShot)
	{
		AutoShotProbe.Tick(this, DeltaSeconds);
		if (AutoShotProbe.IsDone()) return;
	}

	AutoElapsed += DeltaSeconds;

	// AutoJoin: einmal Server_JoinLobby senden, sobald die Verbindung steht.
	if (bAutoJoin && GetNetMode() == NM_Client && JoinElapsed >= 0.f)
	{
		JoinElapsed += DeltaSeconds;
		if (JoinElapsed > 1.0f)
		{
			JoinElapsed = -1.f;
			Server_JoinLobby(G_BFSettings.PlayerName, AutoJoinPassword, AutoJoinProtocolVersion);
			Server_SetCarModel(BFResolveCarModel());
		}
	}

	// NetMatch (P7b): Lobby fuellen, Ready setzen, Match starten und
	// Input-/SimRot-Nachweis sammeln, dann mit NetMatch-Zeile beenden.
	// Host (ListenServer) hat kein JoinElapsed=-1 (nur Clients nach JoinLobby),
	// daher Gate nur fuer Clients auf JoinElapsed < 0.
	if (bNetMatch && (GetNetMode() != NM_Client || JoinElapsed < 0.f))
	{
		ABFGameState* NMGS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr;
		if (NMGS && GetNetMode() == NM_Client)
		{
			if (NMGS->bIsLobbyOpen && NMGS->LobbyPlayers.Num() >= 2 && !bNetMatchReadySent)
			{
				RequestReady();
				bNetMatchReadySent = true;
			}
			// Erst ab Playing (State>=2): waehrend Countdown (State=1) wird die
			// Sim noch nicht gesteppt, SimRot bleibt Kickoff-Orientierung.
			if (NMGS->MatchState >= 2)
			{
				// SimRot-Replikation beobachten: erste Probe merken, Aenderung melden.
				if (ABFCarActor* Car = LocalCar())
				{
					// P10j: Replikationsrate der Fahrzeugzustaende (SimPos/SimRot).
					const double RepNow = FPlatformTime::Seconds();
					const bool bRepChanged = !bNetMatchRepSeen
						|| (Car->SimPos - NetMatchLastRepPos).SizeSquared() > 0.0001
						|| FMath::Abs(Car->SimRot | NetMatchLastRepRot) < 0.999999;
					if (bRepChanged)
					{
						if (bNetMatchRepSeen)
						{
							NetMatchMaxRepGap = FMath::Max(NetMatchMaxRepGap, RepNow - NetMatchLastRepTime);
						}
						else
						{
							bNetMatchRepSeen = true;
							NetMatchFirstRepTime = RepNow;
						}
						NetMatchLastRepTime = RepNow;
						NetMatchLastRepPos = Car->SimPos;
						NetMatchLastRepRot = Car->SimRot;
						++NetMatchRepUpdates;
					}
					// P9 (P7b-Review Fund 6): 3D-Nachweis - Neigung aus SimRot
					// (Vorwaertsachse X), nicht nur Quat-Aenderung.
					NetMatchFwdZMax = FMath::Max(NetMatchFwdZMax,
						FMath::Abs(Car->SimRot.RotateVector(FVector(1.f, 0.f, 0.f)).Z));
					if (!bNetMatchRotSeen) { bNetMatchRotSeen = true; NetMatchFirstRot = Car->SimRot; }
					else if (!bNetMatchRotLogged)
					{
						const float QuatDot = Car->SimRot.X * NetMatchFirstRot.X + Car->SimRot.Y * NetMatchFirstRot.Y
							+ Car->SimRot.Z * NetMatchFirstRot.Z + Car->SimRot.W * NetMatchFirstRot.W;
						if (FMath::Abs(QuatDot) < 0.999f)
						{
							bNetMatchRotLogged = true;
							UE_LOG(LogTemp, Log, TEXT("NetMatch: SimRotChanged=1 Dot=%.4f"), QuatDot);
						}
					}
				}
				if (NetMatchTimer < 0.f) NetMatchTimer = 6.0f;
				NetMatchTimer -= DeltaSeconds;
				if (NetMatchTimer < 0.f)
				{
					// P10j: Senderate, groesster Sendeabstand und Replikationsrate
					// (SimPos/SimRot des eigenen Autos) je Klient.
					const float SendRate = (NetMatchSends > 1 && NetMatchLastSend > NetMatchFirstSend)
						? (float)((NetMatchSends - 1) / (NetMatchLastSend - NetMatchFirstSend)) : 0.f;
					const float RepRate = (NetMatchRepUpdates > 1 && NetMatchLastRepTime > NetMatchFirstRepTime)
						? (float)((NetMatchRepUpdates - 1) / (NetMatchLastRepTime - NetMatchFirstRepTime)) : 0.f;
					UE_LOG(LogTemp, Log, TEXT("NetMatch Ende: Online=1 Lobby=%d State=%d Rocketsim=%d SimRotChanged=%d FwdZMax=%.3f FwdZ3D=%d Sends=%d SendRate=%.1f MaxSendGap=%.1f RepUpdates=%d RepRate=%.1f MaxRepGap=%.1f"),
						NMGS->LobbyPlayers.Num(), NMGS->MatchState, NMGS->bUseRocketSim ? 1 : 0, bNetMatchRotLogged ? 1 : 0,
						NetMatchFwdZMax, NetMatchFwdZMax > 0.2f ? 1 : 0,
						NetMatchSends, SendRate, NetMatchMaxSendGap * 1000.0,
						NetMatchRepUpdates, RepRate, NetMatchMaxRepGap * 1000.0);
					FPlatformMisc::RequestExit(false);
				}
				// Kein return: unten muss SendInput() den distinctive Input absetzen.
			}
		}
		else if (NMGS && NMGS->bIsLobbyOpen && NMGS->LobbyPlayers.Num() >= 2)
		{
			if (!bNetMatchReadySent) { RequestReady(); bNetMatchReadySent = true; }
			bool bAllReady = true;
			for (const FBFLobbyPlayer& P : NMGS->LobbyPlayers) if (!P.bReady) bAllReady = false;
			// Start wiederholen, falls CanStartMatch noch nicht erfuellt ist
			// (z. B. Client-Ready noch nicht repliziert).
			if (bAllReady && NMGS->MatchState < 1)
			{
				if (NetMatchTimer < 0.f) NetMatchTimer = 1.0f;
				NetMatchTimer -= DeltaSeconds;
				if (NetMatchTimer < 0.f) { NetMatchTimer = 1.0f; bNetMatchStarted = true; RequestStartMatch(); }
			}
		}
	}

	// AutoJoin-Erfolg: sobald die Lobby (Host + Client) repliziert ist, kurz
	// halten und dann mit AutoTest-Zeile beenden (nettest/pwdtest erwarten sie).
	if (!bNetMatch && bAutoJoin && !bAutoJoinFinished && GetNetMode() == NM_Client && JoinElapsed < 0.f)
	{
		if (ABFGameState* JoinGS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr)
		{
			if (JoinGS->bIsLobbyOpen && JoinGS->LobbyPlayers.Num() >= 2)
			{
				if (LobbyHoldTimer < 0.f) LobbyHoldTimer = 2.0f;
				LobbyHoldTimer -= DeltaSeconds;
				if (LobbyHoldTimer < 0.f)
				{
					bAutoJoinFinished = true;
					UE_LOG(LogTemp, Log, TEXT("AutoTest Ende: Online=1 Lobby=%d State=%d NetMode=%d"),
						JoinGS->LobbyPlayers.Num(), JoinGS->MatchState, (int32)GetNetMode());
					FPlatformMisc::RequestExit(false);
				}
				return;
			}
		}
	}

	// Abgelehnt: nach kurzer Anzeige zurueck ins Menu reisen (AutoJoin: beenden).
	if (RejectHoldTimer >= 0.f)
	{
		RejectHoldTimer -= DeltaSeconds;
		if (RejectHoldTimer < 0.f)
		{
			G_BFJoinRejected = false;
			if (bAutoJoinFinished)
			{
				UE_LOG(LogTemp, Log, TEXT("AutoTest Ende: Rejected=1 State=%d NetMode=%d"),
					GetWorld() && GetWorld()->GetGameState<ABFGameState>() ? GetWorld()->GetGameState<ABFGameState>()->MatchState : -1,
					(int32)GetNetMode());
				FPlatformMisc::RequestExit(false);
			}
			else
			{
				ClientTravel(MenuMap, ETravelType::TRAVEL_Absolute);
			}
		}
		return;
	}

	// Auto-Tests: nach Ablauf Probe schreiben und sauber beenden.
	// L1 (tools\leistungstest.ps1): laufende CSV-Aufzeichnung vor dem Beenden
	// abschliessen, sonst schreibt der Profiler keine Datei.
#if CSV_PROFILER
	if ((bAutoBot || bAutoTrain) && AutoElapsed > 24.f && FCsvProfiler::Get()->IsCapturing() && !FCsvProfiler::Get()->IsEndCapturePending())
	{
		FCsvProfiler::Get()->EndCapture();
	}
#endif
	if ((bAutoBot || bAutoTrain) && !bProbeWritten && AutoElapsed > 25.f)
	{
		bProbeWritten = true;
		AppendProbeLine(TEXT("FINISH"));
		FPlatformMisc::RequestExit(false);
		AppendProbeLine(TEXT("AFTER_REQUESTEXIT"));
	}

	// Screenshot nach kurzer Wartezeit.
	if (bScreenshot && !bScreenshotDone && AutoElapsed > 3.f)
	{
		bScreenshotDone = true;
		DoScreenshotCapture();
	}

	// Self-Test: Phasen fahren und am Ende JSON schreiben + beenden.
	if (bSelfTestExit && !bSelfTestFinished)
	{
		TickSelfTest(DeltaSeconds);
		if (bSelfTestFinished) return;
	}

	// Eingaben an den Server bzw. lokal einspeisen: jeden Tick genau
	// einmal abtasten und cachen (P10c). Senden mit 1/BFConfig::TickRate
	// (60 Hz) mit dem neuesten Zustand, Jump-Flanken-Latch zwischen Sends;
	// bei !bInMatch setzt die Cadence Latch/Flanke zurueck.
	ABFGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr;
	const bool bInMatch = GS && GS->MatchState >= 1;
	CachedInput = PollInput();
	FBFInput SendInputState;
	if (InputCadence.Tick(DeltaSeconds, CachedInput, bInMatch, SendInputState))
	{
		SendInput(SendInputState);
	}

	// Ping-Messung (nur Clients).
	if (GetNetMode() == NM_Client)
	{
		PingTimer -= DeltaSeconds;
		if (PingTimer <= 0.f)
		{
			PingTimer = 1.f;
			PingSentTime = FPlatformTime::Seconds();
			Server_Ping(PingSentTime);
		}
	}

	// Tastenbelegung (Nutzerauftrag 28.12.2026): Waehrend der Aufnahme einer
	// neuen Taste im Menue/Pausenmenue laeuft diese Abfrage als Rueckfallebene,
	// falls das Menue-Widget keinen Tasten-Fokus hat (Hauptweg:
	// UBFMenuWidget::NativeOnKeyDown). Die Aufnahme zaehlt nur einmal.
	const bool bCapturingKey = MenuWidget && MenuWidget->IsCapturingKey();
	if (bCapturingKey)
	{
		if (MenuWidget->GetCapturingDevice() == 1)
		{
			// Abbrechen mit Start oder Esc (feste Pause-Tasten).
			const bool bPadStart = IsInputKeyDown(EKeys::Gamepad_Special_Right);
			if (bPadStart || IsInputKeyDown(EKeys::Escape))
			{
				MenuWidget->HandleCapturedKey(bPadStart ? EKeys::Gamepad_Special_Right : EKeys::Escape);
			}
			else
			{
				// Controller-Aufnahme (Rueckfallebene fuer Achsen, die kein
				// OnKeyDown liefern): zuerst Staebe/Trigger (staerkste Auslenkung
				// > 0.6), dann Buttons (Rohwert > 0.5).
				static TArray<FKey> PadAxisCandidates;
				static TArray<FKey> PadButtonCandidates;
				if (PadAxisCandidates.Num() == 0)
				{
					TArray<FKey> AllKeys;
					EKeys::GetAllKeys(AllKeys);
					for (const FKey& K : AllKeys)
					{
						if (!K.IsGamepadKey() || !BFIsRebindablePadKey(K) || BFIsGamepadAxisKey(K)) continue;
						if (K == EKeys::Gamepad_LeftX || K == EKeys::Gamepad_LeftY || K == EKeys::Gamepad_RightX || K == EKeys::Gamepad_RightY
							|| K == EKeys::Gamepad_LeftTrigger || K == EKeys::Gamepad_RightTrigger)
							PadAxisCandidates.Add(K);
						else
							PadButtonCandidates.Add(K);
					}
				}
				auto RawPad = [this](const FKey& K) { return PlayerInput ? PlayerInput->GetRawKeyValue(K) : 0.f; };
				FKey Captured = EKeys::Invalid;
				float Best = 0.6f;
				for (const FKey& K : PadAxisCandidates)
				{
					const float Mag = FMath::Abs(RawPad(K));
					if (Mag > Best) { Best = Mag; Captured = K; }
				}
				if (!Captured.IsValid())
				{
					for (const FKey& K : PadButtonCandidates)
					{
						if (RawPad(K) > 0.5f) { Captured = K; break; }
					}
				}
				if (Captured.IsValid()) MenuWidget->HandleCapturedKey(Captured);
			}
		}
		else
		{
			static TArray<FKey> RebindCandidates;
			if (RebindCandidates.Num() == 0)
			{
				TArray<FKey> AllKeys;
				EKeys::GetAllKeys(AllKeys);
				for (const FKey& K : AllKeys)
				{
					// Issue #1: Maustasten nimmt nur UBFMenuWidget::NativeOnPreviewMouseButtonDown
					// an; in dieser Rueckfallebene wuerde der Klick, der die Aufnahme
					// gestartet hat, leicht selbst als Belegung landen.
					if (BFIsMouseButtonKey(K)) continue;
					if (BFIsRebindableKey(K) || K == EKeys::Escape) RebindCandidates.Add(K);
				}
			}
			for (const FKey& K : RebindCandidates)
			{
				if (WasInputKeyJustPressed(K))
				{
					MenuWidget->HandleCapturedKey(K);
					break;
				}
			}
		}
	}

	// Sondertasten (Flanke via vorherigen Zustand). Tasten aus der Belegung
	// (Spielerliste, Ballkamera, Training zuruecksetzen) kommen aus
	// G_BFSettings.KeyBindings (Tastatur + Controller); Esc/Start (Pause)
	// bleiben fest.
	auto Edge = [this](bool& Prev, bool Down) { const bool Hit = Down && !Prev; Prev = Down; return Hit; };
	const FBFKeyBindingTable& Keys = G_BFSettings.KeyBindings;
	auto KbDown = [this](const FKey& K) { return IsInputKeyDown(K); };
	auto PadRaw = [this](const FKey& K) -> float { return PlayerInput ? PlayerInput->GetRawKeyValue(K) : 0.f; };
	const bool bPauseDown = IsInputKeyDown(EKeys::Escape) || IsInputKeyDown(EKeys::Gamepad_Special_Right);
	const bool bTabDown = BFIsKeyboardActionDown(Keys, EBFKeyAction::Scoreboard, KbDown);
	const bool bCamDown = BFIsKeyboardActionDown(Keys, EBFKeyAction::BallCam, KbDown)
		|| BFIsGamepadActionDown(Keys, EBFKeyAction::PadBallCam, PadRaw);
	const bool bResetBallDown = BFIsKeyboardActionDown(Keys, EBFKeyAction::ResetBall, KbDown);
	const bool bResetCarDown = BFIsKeyboardActionDown(Keys, EBFKeyAction::ResetCar, KbDown);
	if (bInMatch && !bCapturingKey && !bPrevCapturingKey)
	{
		if (Edge(bPrevPauseKey, bPauseDown)) TogglePause();
		if (Edge(bPrevTabKey, bTabDown)) TogglePlayerList();
		if (Edge(bPrevCamKey, bCamDown)) ToggleBallCam();
		if (Edge(bPrevResetBallKey, bResetBallDown)) ResetBallTraining();
		if (Edge(bPrevResetCarKey, bResetCarDown)) ResetCarTraining();
	}
	else if (bCapturingKey || bPrevCapturingKey)
	{
		// Waehrend und direkt nach der Tasten-/Controlleraufnahme keine
		// Sondertaste ausloesen; Vorzustaende nachfuehren, damit die
		// aufgenommene Eingabe (z. B. Esc = Abbrechen) kein zweites Ereignis
		// (Pause) ausloest.
		bPrevPauseKey = bPauseDown;
		bPrevTabKey = bTabDown;
		bPrevCamKey = bCamDown;
		bPrevResetBallKey = bResetBallDown;
		bPrevResetCarKey = bResetCarDown;
	}
	bPrevCapturingKey = bCapturingKey;

	// HUD aktualisieren.
	if (bInMatch && HudWidget) HudWidget->UpdateHud();

	// Lobby-Liste periodisch aktualisieren, solange die Lobby sichtbar ist.
	if (MenuWidget && MenuWidget->LobbyPanel && MenuWidget->LobbyPanel->IsVisible())
		RefreshLobbyUI();
}

void ABFPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	// Bewusst keine BindAxis/BindAction: PollInput tastet Tastatur und
	// Gamepad direkt ab (IsInputKeyDown / PlayerInput->GetRawKeyValue,
	// Zuordnung in BFInputMapping.h). Bindings wuerden hier nie
	// ausgewertet und die Gamepad-Achsen blieben unlesbar.
}

ABFGameMode* ABFPlayerController::BFGameMode() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<ABFGameMode>() : nullptr;
}

ABFCarActor* ABFPlayerController::LocalCar() const
{
	if (!GetWorld()) return nullptr;
	ABFGameMode* GM = BFGameMode();
	if (GM)
	{
		const int32 Slot = GM->SlotForController(const_cast<ABFPlayerController*>(this));
		if (Slot >= 0) return GM->FindCarActor(Slot);
	}
	// Ohne Auth-GameMode (Client/Offline): eigenes Auto ueber den replizierten
	// PlayerState-Slot suchen; Offline (Bots/Training) ist es Slot 0.
	int32 OwnSlot = 0;
	if (auto* PS = Cast<ABFPlayerState>(PlayerState)) if (PS->Slot >= 0) OwnSlot = PS->Slot;
	for (TActorIterator<ABFCarActor> It(GetWorld()); It; ++It)
		if ((*It)->Slot == OwnSlot) return *It;
	return nullptr;
}

ABFBallActor* ABFPlayerController::LocalBall() const
{
	if (!GetWorld()) return nullptr;
	if (ABFGameMode* GM = BFGameMode())
		if (ABFBallActor* B = GM->FindBallActor()) return B;
	TActorIterator<ABFBallActor> It(GetWorld());
	if (It) return *It;
	return nullptr;
}

void ABFPlayerController::BuildUI()
{
	if (!IsLocalController()) return;
	MenuWidget = NewObject<UBFMenuWidget>(this);
	if (MenuWidget)
	{
		MenuWidget->SetOwningPlayer(this);
		MenuWidget->AddToViewport(10);
	}
	HudWidget = NewObject<UBFBFHudWidget>(this);
	if (HudWidget)
	{
		HudWidget->SetOwningPlayer(this);
		HudWidget->AddToViewport(9);
		HudWidget->SetVisible(false);
	}
	ShowMainMenu();
}

void ABFPlayerController::ShowMainMenu()
{
	if (HudWidget) HudWidget->SetVisible(false);
	if (MenuWidget) MenuWidget->ShowMain();
	SetInputMode(FInputModeGameAndUI());
	SetShowMouseCursor(true);
}

void ABFPlayerController::RefreshLobbyUI()
{
	if (MenuWidget && MenuWidget->LobbyPanel && MenuWidget->LobbyPanel->IsVisible())
		MenuWidget->RefreshLobby();
}

void ABFPlayerController::StartHosting()
{
	FString Session = TEXT("Blechfussball Arena");
	int32 Port = BFConfig::DefaultPort;
	FString Password;
	if (MenuWidget)
	{
		if (MenuWidget->HostSessionEdit) Session = MenuWidget->HostSessionEdit->GetText().ToString();
		if (MenuWidget->HostPortEdit) Port = FCString::Atoi(*MenuWidget->HostPortEdit->GetText().ToString());
		if (MenuWidget->HostPasswordEdit) Password = MenuWidget->HostPasswordEdit->GetText().ToString();
	}
	G_BFHostPending = true;
	G_BFHostSession = Session;
	G_BFHostFormat = MenuWidget ? MenuWidget->SelectedFormat : 2;
	G_BFHostPassword = Password;
	G_BFHostPort = Port;
	// Plain travel: Listen() mit explizitem Port erfolgt in BeginPlay nach dem Travel.
	ClientTravel(MenuMap, ETravelType::TRAVEL_Absolute);
}

void ABFPlayerController::StartJoining()
{
	FString Address = TEXT("127.0.0.1");
	int32 Port = BFConfig::DefaultPort;
	FString Password;
	if (MenuWidget)
	{
		if (MenuWidget->JoinAddressEdit) Address = MenuWidget->JoinAddressEdit->GetText().ToString();
		if (MenuWidget->JoinPortEdit) Port = FCString::Atoi(*MenuWidget->JoinPortEdit->GetText().ToString());
		if (MenuWidget->JoinPasswordEdit) Password = MenuWidget->JoinPasswordEdit->GetText().ToString();
	}
	G_BFJoinPending = true;
	G_BFJoinName = G_BFSettings.PlayerName;
	G_BFJoinPassword = Password;
	bAutoJoin = true;
	AutoJoinAddress = Address;
	AutoJoinPort = Port;
	AutoJoinPassword = Password;
	JoinElapsed = 0.f;
	ClientTravel(FString::Printf(TEXT("%s:%d"), *Address, Port), ETravelType::TRAVEL_Absolute);
}

void ABFPlayerController::StartBotMatch()
{
	if (ABFGameMode* GM = BFGameMode())
	{
		const int32 Format = MenuWidget ? MenuWidget->SelectedFormat : AutoFormat;
		const int32 Diff = MenuWidget ? MenuWidget->SelectedDifficulty : AutoDifficulty;
		GM->StartOfflineBotMatch(FMath::Clamp(Format, 1, 4), FMath::Clamp(Diff, 0, 2));
	}
	if (MenuWidget) MenuWidget->HideAll();
	if (HudWidget) HudWidget->SetVisible(true);
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void ABFPlayerController::StartTraining()
{
	if (ABFGameMode* GM = BFGameMode())
	{
		const int32 Mode = MenuWidget ? MenuWidget->SelectedTraining : AutoTrainMode;
		GM->StartOfflineTraining(FMath::Clamp(Mode, 0, 2));
	}
	if (MenuWidget) MenuWidget->HideAll();
	if (HudWidget) HudWidget->SetVisible(true);
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void ABFPlayerController::LeaveToMenu()
{
	if (GetNetMode() == NM_Client)
	{
		ClientTravel(MenuMap, ETravelType::TRAVEL_Absolute);
		return;
	}
	if (ABFGameMode* GM = BFGameMode())
		if (GM->IsOnlineLobby() || GM->IsBotMode() || GM->IsTrainingMode())
			GM->ReturnToLobby();
	ShowMainMenu();
}

void ABFPlayerController::QuitFromMenu()
{
	UE_LOG(LogTemp, Log, TEXT("Spiel beenden: RequestExit"));
	FPlatformMisc::RequestExit(false);
}

void ABFPlayerController::RequestStartMatch()
{
	if (GetNetMode() == NM_Client) Server_StartMatch();
	else if (ABFGameMode* GM = BFGameMode()) GM->StartMatch();
}

void ABFPlayerController::RequestReady()
{
	bool bReady = false;
	if (auto* PS = Cast<ABFPlayerState>(PlayerState)) bReady = !PS->bLobbyReady;
	if (GetNetMode() == NM_Client) Server_SetReady(bReady);
	else if (ABFGameMode* GM = BFGameMode()) GM->SetReady(this, bReady);
}

void ABFPlayerController::RequestSwitchTeam()
{
	if (GetNetMode() == NM_Client) Server_SwitchTeam();
	else if (ABFGameMode* GM = BFGameMode()) GM->SwitchTeam(this);
}

void ABFPlayerController::RequestKick()
{
	const int32 Slot = MenuWidget ? MenuWidget->KickTargetSlot : -1;
	if (Slot < 0) return;
	if (GetNetMode() == NM_Client) Server_KickSlot(Slot);
	else if (ABFGameMode* GM = BFGameMode()) GM->KickSlot(Slot);
}

void ABFPlayerController::RequestSetFormat(int32 Format)
{
	if (MenuWidget) MenuWidget->SelectedFormat = Format;
	if (GetNetMode() == NM_Client) Server_SetFormat(Format);
	else if (ABFGameMode* GM = BFGameMode()) GM->SetFormat(Format);
}

void ABFPlayerController::Rematch()
{
	if (GetNetMode() == NM_Client) Server_Rematch();
	else if (ABFGameMode* GM = BFGameMode()) GM->Rematch();
	if (HudWidget) HudWidget->SetVisible(false);
	if (MenuWidget) MenuWidget->ShowLobby();
}

void ABFPlayerController::ReturnToLobby()
{
	if (GetNetMode() == NM_Client) Server_ReturnToLobby();
	else if (ABFGameMode* GM = BFGameMode()) GM->ReturnToLobby();
	if (HudWidget) HudWidget->SetVisible(false);
	if (MenuWidget) MenuWidget->ShowLobby();
	SetInputMode(FInputModeGameAndUI());
	SetShowMouseCursor(true);
}

// N3: Auf beigetretenen Clients existiert kein ABFGameMode, daher baut der
// lokale Client die Arena-Optik (BFArena::Build) einmal pro Welt selbst auf.
// Host/ListenServer/Standalone bauen ueber ABFGameMode::BuildArenaOnce.
void ABFPlayerController::EnsureClientArena()
{
	if (GetNetMode() != NM_Client || !IsLocalController() || !GetWorld()) return;
	if (bClientArenaBuilt && ClientArenaWorld == GetWorld()) return;
	ClientPadVisuals.Reset();
	BFArena::Build(GetWorld(), ClientPadVisuals);
	ClientArenaWorld = GetWorld();
	bClientArenaBuilt = true;
	UE_LOG(LogTemp, Log, TEXT("N3: Arena lokal auf Client aufgebaut (%d PadVisuals)"), ClientPadVisuals.Num());
}

void ABFPlayerController::ApplyArenaLighting()
{
	if (!GetWorld()) return;
	BFArena::ApplyLighting(GetWorld(), BFResolveNightMode());
}

void ABFPlayerController::ApplyNameTagScale()
{
	// Issue #3: Namensschild-Groesse nach "Speichern und zurück" sofort
	// auf alle vorhandenen Autos uebernehmen (Spawn nutzt sie ohnehin).
	if (!GetWorld()) return;
	for (TActorIterator<ABFCarActor> It(GetWorld()); It; ++It) It->ApplyNameTagStyle();
}

void ABFPlayerController::TogglePause()
{
	if (!HudWidget) return;
	ABFGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr;
	if (!GS || GS->MatchState < 1) return;
	bPauseOpen = !bPauseOpen;
	if (MenuWidget) MenuWidget->ShowPause(bPauseOpen);
	if (bPauseOpen) { SetInputMode(FInputModeGameAndUI()); SetShowMouseCursor(true); }
	else { SetInputMode(FInputModeGameOnly()); SetShowMouseCursor(false); }
}

FVector2D ABFPlayerController::CameraStick() const
{
	if (!PlayerInput) return FVector2D::ZeroVector;
	return FVector2D(BFApplyGamepadDeadZone(PlayerInput->GetRawKeyValue(EKeys::Gamepad_RightX)),
		BFApplyGamepadDeadZone(PlayerInput->GetRawKeyValue(EKeys::Gamepad_RightY)));
}

void ABFPlayerController::ToggleBallCam()
{
	bBallCam = !bBallCam;
}

void ABFPlayerController::TogglePlayerList()
{
	if (HudWidget && HudWidget->PlayerListWidget)
	{
		const bool bVisible = HudWidget->PlayerListWidget->IsVisible();
		HudWidget->PlayerListWidget->SetVisibility(bVisible ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
}

void ABFPlayerController::ResetBallTraining()
{
	if (ABFGameMode* GM = BFGameMode())
		if (GM->IsTrainingMode()) GM->ResetTrainingBall();
}

void ABFPlayerController::ResetCarTraining()
{
	if (ABFGameMode* GM = BFGameMode())
		if (GM->IsTrainingMode()) GM->ResetTrainingCar();
}

FBFInput ABFPlayerController::PollInput()
{
	FBFInput In;
	if (!IsLocalController()) return In;
	// -autoshot: waehrend der Fahrtphase Geradeaus (wie SelfTest-Phase 0).
	if (bAutoShot && AutoShotProbe.IsDriving())
	{
		In.Throttle = 1.f;
		In.Pitch = 1.f;
		return In;
	}
	// SelfTest: scriptgesteuerte Eingabe durch das normale Input-Pfad
	// (Tick -> SendInput -> SetLocalInput -> Sim.Step), keine Tastatur noetig.
	if (bSelfTest && bSelfTestRecording)
	{
		switch (SelfTestPhase)
		{
		case 0: In.Throttle = 1.f; break;                                            // geradeaus
		case 1: In.Throttle = 1.f; In.Steer = 1.f; break;                           // lenken
		case 2: In.Throttle = 1.f; In.Boost = true; break;                           // Boost
		case 3: In.Throttle = 1.f; In.Jump = SelfTestPhaseTime < 0.35f; break;      // springen
		default: break;
		}
		// Flugsteuerung spiegeln (wie Bot): Pitch=Throttle, Yaw=Steer, Roll=AirRoll.
		In.Pitch = In.Throttle;
		In.Yaw = In.Steer;
		In.Roll = In.AirRoll;
		return In;
	}
	// NetMatch (P7b): distinctive Input, den der Host eindeutig erkennt.
	if (bNetMatch && GetNetMode() == NM_Client)
	{
		In.Throttle = 0.f; In.Steer = 0.f; In.AirRoll = 0.90f;
		In.Pitch = 0.10f; In.Yaw = 0.50f; In.Roll = 0.90f;
		// P10j: kurze Jump-Pulse (80 ms) und Powerslide-Haltephase (300 ms)
		// je Sekunde - kurze Eingaben und Haltezustand muessen ueber den
		// Netzpfad ankommen (Host zaehlt die Flanken in NetInputStats).
		// (double: float verliert bei der grossen Sekundenzahl die Nachkommastellen)
		const double Phase = FMath::Fmod(FPlatformTime::Seconds(), 1.0);
		In.Jump = Phase < 0.08;
		In.Drift = Phase >= 0.40 && Phase < 0.70;
		return In;
	}
	// Tastatur und Gamepad direkt abfragen (P10e): Es gibt keine
	// BindAxis-/Enhanced-Input-Bindings, daher liefern
	// GetInputAxisValue("Move*") immer 0. Die reine Zuordnung
	// (Deadzone, Vorrang, Vorzeichen) liegt in BFInputMapping.h.
	// Gamepad-Achsen werden als Rohwerte gelesen
	// (PlayerInput->GetRawKeyValue), damit die Deadzone in
	// BFBuildInput genau einmal angewendet wird; GetInputAnalogKeyState
	// bzw. GetKeyValue wuerden die AxisConfig-Deadzone schon vorher
	// rescalen und eine zweite Anwendung falsch machen.
	auto RawGamepadKey = [this](FKey Key) -> float
	{
		return PlayerInput ? PlayerInput->GetRawKeyValue(Key) : 0.f;
	};
	// Waehrend der Tasten-/Controlleraufnahme im Menue/Pausenmenue keine
	// Eingaben einspeisen (die gedrueckte Eingabe soll das Auto nicht
	// bewegen / ausloesen).
	if (MenuWidget && MenuWidget->IsCapturingKey()) return In;
	// Belegung aus G_BFSettings.KeyBindings: Tastatur digital, Controller als
	// Rohwert (GetRawKeyValue), damit die Deadzone in BFApplyGamepadDeadZone
	// genau einmal angewendet wird.
	return BFBuildBoundInput(G_BFSettings.KeyBindings,
		[this](const FKey& K) { return IsInputKeyDown(K); },
		[&RawGamepadKey](const FKey& K) { return RawGamepadKey(K); });
}

void ABFPlayerController::SendInput(const FBFInput& In)
{
	if (!IsLocalController()) return;
	if (GetNetMode() == NM_Client)
	{
		if (bNetMatch)
		{
			// P10j: Senderate und groesster Abstand zwischen zwei Sends.
			const double Now = FPlatformTime::Seconds();
			if (NetMatchSends == 0)
			{
				NetMatchFirstSend = Now;
			}
			else
			{
				NetMatchMaxSendGap = FMath::Max(NetMatchMaxSendGap, Now - NetMatchLastSend);
			}
			NetMatchLastSend = Now;
			++NetMatchSends;
		}
		Server_SendInput(In.Throttle, In.Steer, In.Jump, In.Boost, In.Drift, In.AirRoll, In.Pitch, In.Yaw, In.Roll);
		return;
	}
	if (ABFGameMode* GM = BFGameMode())
	{
		int32 Slot = GM->SlotForController(this);
		if (Slot < 0) Slot = 0; // Offline Bots/Training: menschlicher Slot
		GM->SetLocalInput(Slot, In);
	}
}

void ABFPlayerController::DoScreenshotCapture()
{
	if (ScreenshotPath.IsEmpty()) return;
	const FString Dir = FPaths::GetPath(ScreenshotPath);
	if (!Dir.IsEmpty()) IFileManager::Get().MakeDirectory(*Dir, true);
	FScreenshotRequest::RequestScreenshot(ScreenshotPath, true, false);
	UE_LOG(LogTemp, Log, TEXT("Screenshot angefragt: %s"), *ScreenshotPath);
}

void ABFPlayerController::TickSelfTest(float DeltaSeconds)
{
	SelfTestElapsed += DeltaSeconds;
	ABFGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr;
	ABFCarActor* Car = LocalCar();

	// Warten, bis das Match wirklich laeuft (Countdown 3 s). Dann Startzustand merken.
	if (!bSelfTestRecording)
	{
		if (GS && GS->MatchState == 2 && Car)
		{
			bSelfTestRecording = true;
			SelfTestStartPos = Car->SimPos;
			SelfTestStartBoost = Car->SimBoost;
			SelfTestPhase = 0;
			SelfTestPhaseTime = 0.f;
		}
		else if (SelfTestElapsed > 30.f)
		{
			// Match wurde nicht erreicht: alle Schritte als fehlgeschlagen melden.
			bSelfTestFinished = true;
			FinishSelfTest();
		}
		return;
	}

	// Phasen messen: Strecke, Hoechstgeschwindigkeit, Boost- und Sprungbeobachtung.
	if (Car)
	{
		const FVector Flat = FVector(Car->SimPos.X - SelfTestStartPos.X, Car->SimPos.Y - SelfTestStartPos.Y, 0.f);
		SelfTestMaxDist = FMath::Max(SelfTestMaxDist, Flat.Size());
		SelfTestMaxSpeed = FMath::Max(SelfTestMaxSpeed, Car->SimVel.Size());
		if (Car->bSimBoosting || Car->SimBoost < SelfTestStartBoost - 2.f) bSelfTestBoostObserved = true;
		if (!Car->bSimGrounded || Car->SimPos.Z > SelfTestStartPos.Z + 60.f) bSelfTestAirborneObserved = true;
	}

	SelfTestPhaseTime += DeltaSeconds;
	const float PhaseDuration = SelfTestPhase == 3 ? 1.2f : 1.5f;
	if (SelfTestPhaseTime >= PhaseDuration)
	{
		++SelfTestPhase;
		SelfTestPhaseTime = 0.f;
		if (SelfTestPhase > 3)
		{
			bSelfTestFinished = true;
			FinishSelfTest();
		}
	}
}

void ABFPlayerController::FinishSelfTest()
{
	if (bSelfTestDone) return;
	bSelfTestDone = true;

	ABFGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABFGameState>() : nullptr;
	ABFCarActor* Car = LocalCar();
	ABFBallActor* Ball = LocalBall();
	if (HudWidget) HudWidget->UpdateHud();

	// move: Strecke ab Startposition bzw. erreichte Geschwindigkeit.
	const bool bMove = bSelfTestRecording && (SelfTestMaxDist > 300.f || SelfTestMaxSpeed > 400.f);
	// act: Boost verbraucht/aktiv beobachtet und Sprung (Luftphase) beobachtet.
	const bool bAct = bSelfTestBoostObserved && bSelfTestAirborneObserved;
	// hud: HUD sichtbar, im Viewport und Score-/Zeit-/Boost-Texte gefuellt.
	const bool bHudVisible = HudWidget && HudWidget->IsInViewport() && HudWidget->RootCanvas
		&& HudWidget->RootCanvas->GetVisibility() == ESlateVisibility::Visible;
	const FString Score = HudWidget && HudWidget->ScoreText ? HudWidget->ScoreText->GetText().ToString() : TEXT("");
	const FString Time = HudWidget && HudWidget->TimeText ? HudWidget->TimeText->GetText().ToString() : TEXT("");
	const FString Boost = HudWidget && HudWidget->BoostText ? HudWidget->BoostText->GetText().ToString() : TEXT("");
	const FString Speed = HudWidget && HudWidget->SpeedText ? HudWidget->SpeedText->GetText().ToString() : TEXT("");
	const bool bHud = bHudVisible && !Score.IsEmpty() && Score.Contains(TEXT(":")) && !Time.IsEmpty() && !Boost.IsEmpty() && !Speed.IsEmpty();

	auto Esc = [](FString S) { return S.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\"")); };
	const FString Json = FString::Printf(
		TEXT("{\"version\":1,\"steps\":[{\"step\":\"move\",\"passed\":%s,\"detail\":\"%s\"},{\"step\":\"act\",\"passed\":%s,\"detail\":\"%s\"},{\"step\":\"hud\",\"passed\":%s,\"detail\":\"%s\"}]}"),
		bMove ? TEXT("true") : TEXT("false"),
		*Esc(FString::Printf(TEXT("moved %.0f cm from start, max speed %.0f cm/s, matchState %d, hasCar %s, hasBall %s"),
			SelfTestMaxDist, SelfTestMaxSpeed, GS ? GS->MatchState : -1,
			Car ? TEXT("true") : TEXT("false"), Ball ? TEXT("true") : TEXT("false"))),
		bAct ? TEXT("true") : TEXT("false"),
		*Esc(FString::Printf(TEXT("boost observed %s (%.0f -> %.0f), airborne observed %s"),
			bSelfTestBoostObserved ? TEXT("yes") : TEXT("no"), SelfTestStartBoost, Car ? Car->SimBoost : -1.f,
			bSelfTestAirborneObserved ? TEXT("yes") : TEXT("no"))),
		bHud ? TEXT("true") : TEXT("false"),
		*Esc(FString::Printf(TEXT("visible %s, ScoreText='%s', TimeText='%s', BoostText='%s', SpeedText='%s'"),
			bHudVisible ? TEXT("yes") : TEXT("no"), *Score, *Time, *Boost, *Speed)));

	const FString Dir = FPaths::GetPath(SelfTestPath);
	if (!Dir.IsEmpty()) IFileManager::Get().MakeDirectory(*Dir, true);
	FFileHelper::SaveStringToFile(Json, *SelfTestPath);
	UE_LOG(LogTemp, Log, TEXT("SelfTest geschrieben: %s (%s)"), *SelfTestPath, *Json);
	if (bSelfTestExit) FPlatformMisc::RequestExit(false);
}

void ABFPlayerController::RunSelfTest()
{
	// Fallback ohne --self-test-Exit: FinishSelfTest schreibt das JSON.
	if (!bSelfTestFinished)
	{
		bSelfTestFinished = true;
		FinishSelfTest();
	}
}

void ABFPlayerController::PlayProceduralSound(EBFfXKind FxKind, float Strength, FVector Location)
{
	if (AudioComponent) AudioComponent->PlayProceduralSound(FxKind, Strength, Location);
}

// --- Server-RPCs ---
void ABFPlayerController::Server_SetCarModel_Implementation(int32 Model)
{
	if (ABFPlayerState* PS = Cast<ABFPlayerState>(PlayerState)) PS->CarModel = BFClampCarModel(Model);
}

void ABFPlayerController::Server_JoinLobby_Implementation(const FString& InName, const FString& InPassword, int32 ProtocolVersion)
{
	if (ABFGameMode* GM = BFGameMode()) GM->JoinLobby(this, InName, InPassword, ProtocolVersion);
}

void ABFPlayerController::Server_SetReady_Implementation(bool bReady)
{
	if (ABFGameMode* GM = BFGameMode()) GM->SetReady(this, bReady);
}

void ABFPlayerController::Server_SwitchTeam_Implementation()
{
	if (ABFGameMode* GM = BFGameMode()) GM->SwitchTeam(this);
}

void ABFPlayerController::Server_SetFormat_Implementation(int32 Format)
{
	if (ABFGameMode* GM = BFGameMode()) GM->SetFormat(Format);
}

void ABFPlayerController::Server_StartMatch_Implementation()
{
	if (ABFGameMode* GM = BFGameMode()) GM->StartMatch();
}

void ABFPlayerController::Server_KickSlot_Implementation(int32 Slot)
{
	if (ABFGameMode* GM = BFGameMode()) GM->KickSlot(Slot);
}

void ABFPlayerController::Server_Rematch_Implementation()
{
	if (ABFGameMode* GM = BFGameMode()) GM->Rematch();
}

void ABFPlayerController::Server_ReturnToLobby_Implementation()
{
	if (ABFGameMode* GM = BFGameMode()) GM->ReturnToLobby();
}

void ABFPlayerController::Server_SendInput_Implementation(float Throttle, float Steer, bool Jump, bool Boost, bool Drift, float AirRoll, float Pitch, float Yaw, float Roll)
{
	// P5b (P4-Auflage): alle Achsen auf -1..1 klemmen, NaN -> 0.
	if (ABFGameMode* GM = BFGameMode())
		GM->SetClientInput(this, FBFInput(BFClampInputAxis(Throttle), BFClampInputAxis(Steer), Jump, Boost, Drift,
			BFClampInputAxis(AirRoll), BFClampInputAxis(Pitch), BFClampInputAxis(Yaw), BFClampInputAxis(Roll)));
}

void ABFPlayerController::Server_Ping_Implementation(double SentTime)
{
	Client_Pong(SentTime);
}

// --- Client-RPCs ---
void ABFPlayerController::Client_Pong_Implementation(double SentTime)
{
	if (auto* PS = Cast<ABFPlayerState>(PlayerState))
		PS->PingMs = FMath::Max(0, (int32)((FPlatformTime::Seconds() - SentTime) * 1000.0));
}

void ABFPlayerController::Client_PlayFX_Implementation(int32 Kind, float Strength, FVector Pos)
{
	PlayProceduralSound((EBFfXKind)Kind, Strength, Pos);
}

void ABFPlayerController::Client_ShowMessage_Implementation(const FString& Text)
{
	if (MenuWidget) MenuWidget->SetStatus(Text);
	if (HudWidget && HudWidget->InfoText)
		HudWidget->InfoText->SetText(FText::FromString(Text));
}

void ABFPlayerController::Client_JoinRejected_Implementation(const FString& Reason)
{
	// P9 (P7b-Review Fund 6): Grund ins Client-Log (nettest.ps1 prueft auf "Protokollversion").
	UE_LOG(LogTemp, Log, TEXT("JoinRejected: %s"), *Reason);
	G_BFJoinRejected = true;
	if (bAutoJoin) bAutoJoinFinished = true; // AutoJoin-Test: nach Hold beenden statt Menu-Loop
	if (MenuWidget) MenuWidget->SetStatus(Reason.IsEmpty() ? TEXT("Beitritt abgelehnt!") : Reason);
	RejectHoldTimer = 1.5f;
}

void ABFPlayerController::Client_ShowResults_Implementation()
{
	if (HudWidget) HudWidget->SetVisible(false);
	if (MenuWidget)
	{
		MenuWidget->SetMenuEnabled(true);
		MenuWidget->ShowResults(true);
	}
	SetInputMode(FInputModeGameAndUI());
	SetShowMouseCursor(true);
}
