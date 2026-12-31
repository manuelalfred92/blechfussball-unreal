#include "BFGameMode.h"
#include "BFPhysics.h"
#include "BFGameState.h"
#include "BFPlayerState.h"
#include "BFPlayerController.h"
#include "BFCarActor.h"
#include "BFCarCatalog.h"
#include "BFSettings.h"
#include "BFBallActor.h"
#include "BFConfig.h"
#include "BFDebug.h"
#include "BFProfile.h"
#include "BFRocketSim.h"
#include "BFAudio.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

bool G_BFHostPending = false;
FString G_BFHostSession = TEXT("Blechfussball Arena");
int32 G_BFHostFormat = 2;
FString G_BFHostPassword;
int32 G_BFHostPort = 7777;
bool G_BFJoinPending = false;
FString G_BFJoinName = TEXT("Spieler");
FString G_BFJoinPassword;
bool G_BFJoinRejected = false;

ABFGameMode::ABFGameMode()
{
	PrimaryActorTick.bCanEverTick = true; // sonst laeuft Tick() (60-Hz-Sim) nie
	PlayerControllerClass = ABFPlayerController::StaticClass();
	PlayerStateClass = ABFPlayerState::StaticClass();
	GameStateClass = ABFGameState::StaticClass();
	bUseSeamlessTravel = false;
}

ABFGameState* ABFGameMode::GS() const { return GetGameState<ABFGameState>(); }

void ABFGameMode::BeginPlay()
{
	Super::BeginPlay();
	// P10j: Netzmessung nur im NetMatch-Test (-netmatch), reine Diagnose.
	bMeasureNetInput = FParse::Param(FCommandLine::Get(), TEXT("netmatch"));
	// P12: Profil zuerst (vor allen anderen Schaltern), damit Hitbox-
	// Standard und Sichtmassstab aus dem aktiven Profil kommen.
	BFApplyPhysicsProfileFromCommandLine();
	{
		const FBFPhysicsProfileData& PD = GetBFPhysicsProfileData();
		UE_LOG(LogTemp, Log, TEXT("bf.Profile=%s HitboxMode=%d CarVisualScale=%.2f Camera=%.1f/%.1f/%.1f"),
			*BFPhysicsProfileName(GetBFPhysicsProfile()), PD.HitboxMode, PD.CarVisualScale, PD.CameraDistance, PD.CameraHeight, PD.CameraFov);
	}
	// Physik-Schalter zentral und vor erster Sim-Nutzung auslesen
	// (token-genau; Standard RocketSim, Legacy nur mit -physics=legacy).
	{
		const EBFPhysBackend Backend = BFPhysicsBackendFromCommandLine(FCommandLine::Get());
		SetBFPhysicsBackend(Backend);
		UE_LOG(LogTemp, Log, TEXT("BFPhysics: Backend=%s (Standard: rocketsim)"),
			Backend == EBFPhysBackend::RocketSim ? TEXT("rocketsim") : TEXT("legacy"));
		if (ABFGameState* S = GS()) S->bUseRocketSim = Backend == EBFPhysBackend::RocketSim;
		// P9-Testknopf Ballmasse: -bf.BallMassScale=<0.5..3.0>, Standard
		// BFConfig::BallMassScale = 1.0 (RL-Referenz, Ballmasse 30).
		// Nur RocketSim nutzt den Wert (Legacy
		// bleibt unveraendert), geloggt wird er in jedem Fall.
		SetBFBallMassScale(BFParseBallMassScaleFromCommandLine(FCommandLine::Get()));
		UE_LOG(LogTemp, Log, TEXT("bf.BallMassScale=%f (Ballmasse=%f)"),
			GetBFBallMassScale(), BFConfig::BallMass * GetBFBallMassScale());
		// P9-Testknopf Lenkung: -bf.SteerScale=<0.5..2.0>, Standard
		// BFConfig::SteerScale = 1.0 (RL-Referenz). Nur RocketSim-Adapter
		// nutzt den Wert (Legacy bleibt unverändert), geloggt wird er
		// in jedem Fall.
		SetBFSteerScale(BFParseSteerScaleFromCommandLine(FCommandLine::Get()));
		UE_LOG(LogTemp, Log, TEXT("bf.SteerScale=%f"), GetBFSteerScale());
		// P11-5-Testknopf Schwerkraft: -bf.GravityScale=<0.8..1.5>,
		// Standard BFConfig::GravityScale = 1.0 (RL-Referenz). Nur
		// RocketSim nutzt den Wert (Legacy bleibt unverändert),
		// geloggt wird er in jedem Fall.
		SetBFGravityScale(BFParseGravityScaleFromCommandLine(FCommandLine::Get()));
		UE_LOG(LogTemp, Log, TEXT("bf.GravityScale=%f"), GetBFGravityScale());
		// P11-7-Testknopf Balltreffer: -bf.BallHitScale=<0.3..1.5>,
		// Standard BFConfig::BallHitScale = 1.0 (RL-Referenz). Nur
		// RocketSim nutzt den Wert (Legacy bleibt unverändert),
		// geloggt wird er in jedem Fall.
		SetBFBallHitScale(BFParseBallHitScaleFromCommandLine(FCommandLine::Get()));
		UE_LOG(LogTemp, Log, TEXT("bf.BallHitScale=%f"), GetBFBallHitScale());
		// P11-2: -bf.CarPivot=0|1 (Standard 1, reine Optik); einmal geloggt,
		// vor dem ersten SpawnMatchActors gesetzt. Auf Clients setzt ihn
		// zusaetzlich ABFCarActor::BeginPlay.
		BFApplyCarPivotFromCommandLine();
		// P11-3/P12e: -bf.HitboxMode=0|1|2 (Standard = Profil: rl_nah 2,
		// custom 1); einmal geloggt, an BFRS uebergeben, bevor das erste
		// AddOctaneCar laeuft (Host entscheidet; FBFPhysicsRocketSim::Init
		// reicht ihn ebenfalls durch).
		BFApplyHitboxModeFromCommandLine();
		BFRS::SetHitboxMode(GetBFHitboxMode());
	}
	// L2: Einstellungen vor dem Arena-Aufbau laden (der Rasen liest die
	// Detailstufe); der PlayerController laedt sie spaeter erneut, idempotent.
	G_BFSettings.Load();
	BuildArenaOnce();
	if (GetNetMode() != NM_Standalone)
	{
		if (G_BFHostPending)
		{
			FString S = G_BFHostSession; int32 F = G_BFHostFormat; FString P = G_BFHostPassword; int32 Port = G_BFHostPort;
			G_BFHostPending = false;
			InitListeningLobby(S, F, P, Port);
		}
		else if (GetNetMode() == NM_ListenServer && !bOnline)
		{
			// Listen-Server ohne Host-Übergabe: Standard-Lobby.
			// !bOnline: Controller hat nach plain Travel selbst Listen()+InitListeningLobby
			// aufgerufen; eine Standard-Lobby duerfte das nicht ueberschreiben.
			InitListeningLobby(TEXT("Blechfussball Arena"), 2, TEXT(""), BFConfig::DefaultPort);
		}
	}
}

void ABFGameMode::BuildArenaOnce()
{
	if (bArenaBuilt || !GetWorld()) return;
	BFArena::Build(GetWorld(), PadVisuals);
	bArenaBuilt = true;
	int32 ActorCount = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) ++ActorCount;
	UE_LOG(LogTemp, Log, TEXT("BuildArenaOnce: %d Actors, %d PadVisuals"), ActorCount, PadVisuals.Num());
}

void ABFGameMode::InitListeningLobby(const FString& Session, int32 Format, const FString& Password, int32 Port)
{
	if (GetNetMode() == NM_Client) return;
	bOnline = true; bTraining = false; bOfflineBots = false; bMatchRunning = false;
	PendingPassword = Password; PendingPort = Port;
	ABFGameState* S = GS();
	if (S)
	{
		S->SessionName = Session;
		S->Format = FMath::Clamp(Format, 1, 4);
		S->bUseRocketSim = GetBFPhysicsBackend() == EBFPhysBackend::RocketSim;
		S->bIsLobbyOpen = true;
		S->bIsTraining = false;
		S->bIsOfflineBots = false;
		S->MatchState = 0;
	}
}

void ABFGameMode::AddLobbyPlayerFor(ABFPlayerState* PS)
{
	if (!PS) return;
	ABFGameState* S = GS();
	if (!S) return;
	if (PS->PeerId == 0) PS->PeerId = NextPeerId++;
	if (S->FindByPeer(PS->PeerId)) { PS->bJoinedLobby = true; return; }
	FBFLobbyPlayer Entry;
	Entry.Name = PS->PlayerNameText.IsEmpty() ? TEXT("Spieler") : PS->PlayerNameText;
	Entry.PeerId = PS->PeerId;
	Entry.bIsHost = S->LobbyPlayers.IsEmpty();
	// Team mit weniger Spielern wählen (Host zuerst Blau).
	int32 Blue = S->TeamCount(0), Orange = S->TeamCount(1);
	Entry.Team = (Blue <= Orange) ? 0 : 1;
	if (Entry.bIsHost) Entry.Team = 0;
	Entry.bReady = false;
	Entry.bConnected = true;
	Entry.Slot = -1;
	S->LobbyPlayers.Add(Entry);
	UE_LOG(LogTemp, Log, TEXT("HostTest: Lobby=%d"), S->LobbyPlayers.Num());
	PS->bIsHost = Entry.bIsHost;
	PS->Team = Entry.Team;
	PS->bJoinedLobby = true;
}

void ABFGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (!NewPlayer) return;
	// Der eigene Host-Spieler kann vor BeginPlay (bOnline=true) einloggen;
	// die Tick-Nachlese registriert ihn dann.
	if (bOnline)
		AddLobbyPlayerFor(PlayerStateFor(NewPlayer));
}

void ABFGameMode::Logout(AController* ExitingPlayer)
{
	if (bOnline)
	{
		if (auto* PC = Cast<APlayerController>(ExitingPlayer))
		{
			if (auto* PS = PlayerStateFor(PC))
			{
				if (ABFGameState* S = GS())
				{
					for (int32 i = S->LobbyPlayers.Num() - 1; i >= 0; --i)
						if (S->LobbyPlayers[i].PeerId == PS->PeerId) S->LobbyPlayers.RemoveAtSwap(i);
				}
			}
		}
	}
	Super::Logout(ExitingPlayer);
}

void ABFGameMode::RemoveLobbyPlayerFor(APlayerController* PC)
{
	if (!PC || !bOnline) return;
	if (ABFPlayerState* PS = PlayerStateFor(PC))
	{
		if (ABFGameState* S = GS())
		{
			for (int32 i = S->LobbyPlayers.Num() - 1; i >= 0; --i)
				if (S->LobbyPlayers[i].PeerId == PS->PeerId) S->LobbyPlayers.RemoveAtSwap(i);
			UE_LOG(LogTemp, Log, TEXT("HostTest: Lobby=%d"), S->LobbyPlayers.Num());
		}
	}
}

void ABFGameMode::JoinLobby(APlayerController* PC, const FString& Name, const FString& Password, int32 ProtocolVersion)
{
	if (!bOnline || !PC) return;
	if (ProtocolVersion != BFConfig::ProtocolVersion)
	{
		UE_LOG(LogTemp, Log, TEXT("HostTest: Reject Name='%s' Reason=ProtocolVersion Got=%d Expected=%d"), *Name, ProtocolVersion, BFConfig::ProtocolVersion);
		const FString Reason = FString::Printf(TEXT("Beitritt abgelehnt: Protokollversion %d nicht kompatibel (Host erwartet %d)!"), ProtocolVersion, BFConfig::ProtocolVersion);
		if (auto* BFPC = Cast<ABFPlayerController>(PC))
		{
			BFPC->Client_ShowMessage(Reason);
			BFPC->Client_JoinRejected(Reason);
		}
		RemoveLobbyPlayerFor(PC); // sofort entfernen, nicht erst beim Logout
		PC->ClientTravel(FString(), ETravelType::TRAVEL_Absolute);
		return;
	}
	if (!PendingPassword.IsEmpty() && Password != PendingPassword)
	{
		UE_LOG(LogTemp, Log, TEXT("HostTest: Reject Name='%s' Reason=Password"), *Name);
		const FString Reason = TEXT("Beitritt abgelehnt: falsches Passwort!");
		if (auto* BFPC = Cast<ABFPlayerController>(PC))
		{
			BFPC->Client_ShowMessage(Reason);
			BFPC->Client_JoinRejected(Reason);
		}
		RemoveLobbyPlayerFor(PC);
		PC->ClientTravel(FString(), ETravelType::TRAVEL_Absolute);
		return;
	}
	ABFPlayerState* PS = PlayerStateFor(PC);
	if (!PS) return;
	PS->PlayerNameText = Name.IsEmpty() ? TEXT("Spieler") : Name;
	if (ABFGameState* S = GS())
	{
		if (FBFLobbyPlayer* E = S->FindByPeer(PS->PeerId))
		{
			E->Name = PS->PlayerNameText;
			E->bConnected = true;
		}
	}
	if (auto* BFPC = Cast<ABFPlayerController>(PC)) BFPC->Client_ShowMessage(TEXT("Verbunden: " + PS->PlayerNameText));
}

void ABFGameMode::SetReady(APlayerController* PC, bool Ready)
{
	if (!bOnline || !PC) return;
	ABFPlayerState* PS = PlayerStateFor(PC);
	if (!PS) return;
	PS->bLobbyReady = Ready;
	if (ABFGameState* S = GS())
		if (FBFLobbyPlayer* E = S->FindByPeer(PS->PeerId)) E->bReady = Ready;
}

void ABFGameMode::SwitchTeam(APlayerController* PC)
{
	if (!bOnline || !PC || bMatchRunning) return;
	ABFPlayerState* PS = PlayerStateFor(PC);
	if (!PS) return;
	ABFGameState* S = GS();
	if (!S) return;
	int32 Target = PS->Team == 0 ? 1 : 0;
	if (S->TeamCount(Target) >= S->Format) return;
	PS->Team = Target;
	if (FBFLobbyPlayer* E = S->FindByPeer(PS->PeerId)) E->Team = Target;
}

void ABFGameMode::SetFormat(int32 Format)
{
	if (!bOnline || bMatchRunning) return;
	ABFGameState* S = GS();
	if (!S) return;
	// Nur Host darf das Format ändern.
	bool bHost = false;
	for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
		if (PC->IsLocalController())
			if (auto* PS = PlayerStateFor(PC)) bHost = PS->bIsHost;
	if (!bHost) return;
	Format = FMath::Clamp(Format, 1, 4);
	// Keine Auto-Kicks: zu viele Spieler bleiben in der Lobby (CanStartMatch
	// blockiert den Start, bis die Lobby wieder Format*2 Spieler hat).
	// Teams neu verteilen: erste Format Blau, Rest Orange.
	for (int32 i = 0; i < S->LobbyPlayers.Num(); ++i)
	{
		int32 Team = i < Format ? 0 : 1;
		S->LobbyPlayers[i].Team = Team;
		for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
			if (auto* PS = PlayerStateFor(PC))
				if (PS->PeerId == S->LobbyPlayers[i].PeerId) PS->Team = Team;
	}
	S->Format = Format;
	// Formatwechsel setzt die Bereitschaft zurueck.
	for (auto& P : S->LobbyPlayers) P.bReady = false;
	for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (auto* PS = PlayerStateFor(*It)) PS->bLobbyReady = false;
	if (S->LobbyPlayers.Num() > Format * 2)
		BroadcastMessage(FString::Printf(TEXT("Format %dx%d gesetzt: %d Spieler in der Lobby - ueberzuehlige muessen selbst verlassen oder vom Host gekickt werden."), Format, Format, S->LobbyPlayers.Num()));
}

void ABFGameMode::StartMatch()
{
	ABFGameState* S = GS();
	if (!S || bMatchRunning) return;
	// Nur Host darf starten.
	bool bHost = false;
	for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
		if (PC->IsLocalController())
			if (auto* PS = PlayerStateFor(PC)) bHost = PS->bIsHost;
	if (!bHost && GetNetMode() != NM_Standalone) return;
	if (!S->CanStartMatch())
	{
		BroadcastMessage(TEXT("Match kann noch nicht starten: alle Spieler muessen bereit sein und beide Teams voll sein."));
		return;
	}
	// Slots: Blau zuerst (Reihenfolge = Beitrittsreihenfolge), dann Orange.
	TArray<FString> Names;
	for (int32 Team = 0; Team < 2; ++Team)
		for (const auto& P : S->LobbyPlayers)
			if (P.Team == Team) Names.Add(P.Name);
	int32 Slot = 0;
	for (int32 Team = 0; Team < 2; ++Team)
		for (int32 i = 0; i < S->LobbyPlayers.Num(); ++i)
			if (S->LobbyPlayers[i].Team == Team)
			{
				S->LobbyPlayers[i].Slot = Slot;
				for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
					if (auto* PS = PlayerStateFor(PC))
						if (PS->PeerId == S->LobbyPlayers[i].PeerId) { PS->Slot = Slot; break; }
				++Slot;
			}
	// Issue #2: Zerstörung aus der Modus-Wahl (Bots/Hosten) uebernehmen.
	Sim.SetDemolitionEnabled(G_BFSettings.bDemolition);
	UE_LOG(LogTemp, Log, TEXT("Modus: Zerstörung=%s"), G_BFSettings.bDemolition ? TEXT("AN") : TEXT("AUS"));
	ResolveMatchModels(S->Format);
	Sim.Setup(S->Format, Names, false, 0);
	Sim.Start();
	bMatchRunning = true; bResultsSent = false; bTraining = false; bOfflineBots = false;
	S->bIsLobbyOpen = false;
	SpawnMatchActors();
	SyncReplicatedState();
	BroadcastMessage(TEXT("Match startet!"));
}

void ABFGameMode::KickSlot(int32 Slot)
{
	if (!bOnline || bMatchRunning) return;
	ABFGameState* S = GS();
	if (!S) return;
	for (int32 i = 0; i < S->LobbyPlayers.Num(); ++i)
	{
		if (S->LobbyPlayers[i].Slot != Slot) continue;
		uint64 Peer = S->LobbyPlayers[i].PeerId;
		S->LobbyPlayers.RemoveAtSwap(i);
		for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
			if (auto* PS = PlayerStateFor(PC))
				if (PS->PeerId == Peer) PC->ClientTravel(FString(), ETravelType::TRAVEL_Absolute);
		break;
	}
}

void ABFGameMode::Rematch()
{
	if (GetNetMode() == NM_Client) return;
	if (bOfflineBots) { StartOfflineBotMatch(Sim.TeamSize, Difficulty); return; }
	if (bTraining) { StartOfflineTraining(Sim.TrainingMode); return; }
	if (bOnline)
	{
		// Alle bereit setzen und erneut starten (nur Host).
		if (ABFGameState* S = GS())
		{
			S->bIsLobbyOpen = true;
			for (auto& P : S->LobbyPlayers) P.bReady = false;
			SyncReplicatedState();
		}
	}
}

void ABFGameMode::ReturnToLobby()
{
	if (GetNetMode() == NM_Client) return;
	CleanupActors();
	bMatchRunning = false;
	Sim.State = EBFMatchState::Idle;
	if (bOnline)
	{
		if (ABFGameState* S = GS())
		{
			S->bIsLobbyOpen = true;
			for (auto& P : S->LobbyPlayers) { P.bReady = false; P.Slot = -1; }
			SyncReplicatedState();
		}
	}
	else
	{
		if (ABFGameState* S = GS()) S->MatchState = 0;
	}
}

void ABFGameMode::StartOfflineBotMatch(int32 Format, int32 Diff)
{
	if (GetNetMode() == NM_Client) return;
	Difficulty = FMath::Clamp(Diff, 0, 2);
	bOnline = false; bOfflineBots = true; bTraining = false;
	TArray<FString> Names;
	Names.Add(TEXT("Spieler"));
	for (int32 i = 1; i < Format * 2; ++i) Names.Add(FString::Printf(TEXT("Bot %d"), i));
	// Issue #2: Zerstörung aus der Modus-Wahl (Bots).
	Sim.SetDemolitionEnabled(G_BFSettings.bDemolition);
	UE_LOG(LogTemp, Log, TEXT("Modus: Zerstörung=%s"), G_BFSettings.bDemolition ? TEXT("AN") : TEXT("AUS"));
	ResolveMatchModels(Format);
	Sim.Setup(Format, Names, false, 0);
	Sim.Start();
	SetupBots(Format);
	bMatchRunning = true; bResultsSent = false;
	if (ABFGameState* S = GS())
	{
		S->LobbyPlayers.Reset();
		for (int32 i = 0; i < Format * 2; ++i)
		{
			FBFLobbyPlayer P; P.Name = Names[i]; P.Team = i < Format ? 0 : 1; P.bReady = true; P.bConnected = true; P.Slot = i; P.bIsHost = i == 0;
			S->LobbyPlayers.Add(P);
		}
		S->Format = Format;
		S->bIsLobbyOpen = false; S->bIsOfflineBots = true; S->bIsTraining = false;
	}
	SpawnMatchActors();
	SyncReplicatedState();
}

void ABFGameMode::StartOfflineTraining(int32 Mode)
{
	if (GetNetMode() == NM_Client) return;
	bOnline = false; bOfflineBots = false; bTraining = true;
	TArray<FString> Names = { TEXT("Spieler"), TEXT("Training") };
	// Issue #2: Zerstörung aus der Modus-Wahl (Training).
	Sim.SetDemolitionEnabled(G_BFSettings.bDemolition);
	UE_LOG(LogTemp, Log, TEXT("Modus: Zerstörung=%s"), G_BFSettings.bDemolition ? TEXT("AN") : TEXT("AUS"));
	ResolveMatchModels(1);
	Sim.Setup(1, Names, true, FMath::Clamp(Mode, 0, 2));
	Sim.Start();
	bMatchRunning = true; bResultsSent = false;
	if (ABFGameState* S = GS())
	{
		S->bIsLobbyOpen = false; S->bIsTraining = true; S->bIsOfflineBots = false;
		S->Format = 1;
	}
	SpawnMatchActors();
	SyncReplicatedState();
}

void ABFGameMode::SetupBots(int32 Format)
{
	Bots.Reset();
	for (int32 i = 0; i < Format * 2; ++i)
	{
		if (i == 0) continue; // Mensch
		BFBotAI Bot;
		Bot.Setup(i, i < Format ? 0 : 1, Difficulty);
		Bots.Add(Bot);
	}
}

void ABFGameMode::ResetTrainingBall()
{
	if (!bTraining) return;
	Sim.DebugSetBall(FVector(0, 0, BFConfig::BallRadius + 2.f), FVector::ZeroVector);
	if (Sim.TrainingMode != 0) Sim.SpawnTrainingBallPublic();
	if (BallActor) BallActor->SetSimState(Sim.Ball.Pos, Sim.Ball.Vel, Sim.Ball.Rot, Sim.Ball.AngVel);
	SyncReplicatedState();
}

void ABFGameMode::DebugPlaceForShot(int32 Slot, const FVector& CarPos, const FQuat& CarRot, const FVector& BallPos)
{
	if (!bTraining) return;
	Sim.DebugSetCar(Slot, CarPos, 0.f, 33.f, CarRot, FVector::ZeroVector, true);
	Sim.DebugSetBall(BallPos, FVector::ZeroVector);
}

void ABFGameMode::ResetTrainingCar()
{
	if (!bTraining || Sim.Cars.IsEmpty()) return;
	FVector P; float Y;
	FBFSim::KickoffPosition(1, 0, P, Y);
	Sim.DebugSetCar(0, P, Y, BFConfig::BoostStart);
	if (ABFCarActor* A = FindCarActor(0))
		A->SetSimState(Sim.Cars[0].Pos, Sim.Cars[0].Vel, Sim.Cars[0].Rot, Sim.Cars[0].AngVel, Sim.Cars[0].Boost, true, true, false, false, 0);
}

void ABFGameMode::CleanupActors()
{
	for (ABFCarActor* A : CarActors) if (IsValid(A)) A->Destroy();
	CarActors.Reset();
	if (IsValid(BallActor)) BallActor->Destroy();
	BallActor = nullptr;
}

void ABFGameMode::ResolveMatchModels(int32 Format)
{
	// Sichtmodelle: Spieler bekommen ihre Wahl, Bots noch freie Modelle.
	TMap<int32, int32> ChosenModels;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC) continue;
		const ABFPlayerState* PS = PlayerStateFor(PC);
		const int32 Slot = SlotForController(PC);
		if (PC->IsLocalController()) ChosenModels.Add(Slot >= 0 ? Slot : 0, BFResolveCarModel());
		else if (PS && Slot >= 0) ChosenModels.Add(Slot, PS->CarModel);
	}
	TSet<int32> UsedModels;
	for (const auto& Pair : ChosenModels) UsedModels.Add(Pair.Value);
	MatchModels.Reset();
	Sim.CarHitboxes.Reset();
	for (int32 Slot = 0; Slot < Format * 2; ++Slot)
	{
		int32 Model = 0;
		if (const int32* Chosen = ChosenModels.Find(Slot))
		{
			Model = *Chosen;
		}
		else
		{
			// Bot: feste Reihenfolge ueber den Katalog, bereits belegte ueberspringen.
			for (int32 k = 0; k < BFCarModelCount; ++k)
			{
				Model = 1 + (Slot * 3 + k) % (BFCarModelCount - 1);
				if (!UsedModels.Contains(Model)) break;
			}
			UsedModels.Add(Model);
		}
		MatchModels.Add(Model);
		Sim.CarHitboxes.Add(BFGetVisualCarModel(Model)->Hitbox);
	}
}

void ABFGameMode::SpawnMatchActors()
{
	CleanupActors();
	BuildArenaOnce();
	for (int32 i = 0; i < Sim.Cars.Num(); ++i)
	{
		if (bTraining && i != 0) continue;
		const FSimCar& C = Sim.Cars[i];
		// P11-2: Actor-Ursprung = angezeigte SimPos (Modus 1) bzw. Sichtmitte
		// in Welt-Hochachse (Modus 0); Kinder tragen den Versatz.
		ABFCarActor* A = GetWorld()->SpawnActor<ABFCarActor>(ABFCarActor::StaticClass(), FTransform(C.Rot, BFConfig::BFCarActorOrigin(C.Pos, GetBFCarPivot() != 0)));
		if (!A) continue;
		A->Slot = C.Slot; A->Team = C.Team;
		A->PlayerNameText = (i < Sim.Names.Num()) ? Sim.Names[i] : TEXT("Spieler");
		if (A->NameTag) A->NameTag->SetText(FText::FromString(A->PlayerNameText));
		A->CarModel = MatchModels.IsValidIndex(C.Slot) ? MatchModels[C.Slot] : 0;
		A->SetTeamVisual(C.Team);
		A->ApplyCarModel();
		A->SetSimState(C.Pos, C.Vel, C.Rot, C.AngVel, C.Boost, C.Active, C.Grounded, C.Supersonic, C.Boosting, C.RespawnTimer);
		CarActors.Add(A);
	}
	BallActor = GetWorld()->SpawnActor<ABFBallActor>(ABFBallActor::StaticClass(), FTransform(Sim.Ball.Rot, Sim.Ball.Pos));
	if (BallActor) BallActor->SetSimState(Sim.Ball.Pos, Sim.Ball.Vel, Sim.Ball.Rot, Sim.Ball.AngVel);
}

void ABFGameMode::SyncReplicatedState()
{
	ABFGameState* S = GS();
	if (!S) return;
	S->MatchState = (int32)Sim.State;
	S->bUseRocketSim = Sim.bUseRocketSim;
	S->TimeLeft = Sim.TimeLeft;
	S->Countdown = Sim.Countdown;
	S->GoalPause = Sim.GoalPause;
	S->bOvertime = Sim.Overtime;
	S->ScoreBlue = Sim.Score[0];
	S->ScoreOrange = Sim.Score[1];
	S->Winner = Sim.Winner;
	S->TrainingGoals = Sim.TrainingGoals;
	S->TrainingAttempts = Sim.TrainingAttempts;
	S->TrainingStreak = Sim.TrainingStreak;
	S->TrainingBestStreak = Sim.TrainingBestStreak;
	S->TrainingMode = Sim.TrainingMode;
	S->PadActive.Reset();
	for (const auto& P : Sim.Pads) S->PadActive.Add(P.Active);
}

void ABFGameMode::HandleEvents(const TArray<FMatchEvent>& Events)
{
	auto PlayFXAll = [this](int32 Kind, float Strength, FVector Pos)
	{
		for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
			if (auto* BFPC = Cast<ABFPlayerController>(*It)) BFPC->Client_PlayFX(Kind, Strength, Pos);
	};
	for (const auto& E : Events)
	{
		if (E.Type == TEXT("goal"))
		{
			if (ABFGameState* S = GS())
			{
				S->LastGoalText = FString::Printf(TEXT("%s%s!  %s"), *E.Name, E.OwnGoal ? TEXT(" (Eigenes Tor)") : TEXT(""), E.Team == 0 ? TEXT("Blau schiesst!") : TEXT("Orange schiesst!"));
				BroadcastMessage(S->LastGoalText);
			}
			PlayFXAll((int32)EBFfXKind::Goal, 1.0f, E.Pos);
		}
		else if (E.Type == TEXT("demolition"))
		{
			BroadcastMessage(TEXT("Demolition!"));
			PlayFXAll((int32)EBFfXKind::Demolition, 1.0f, E.Pos);
		}
		else if (E.Type == TEXT("overtime"))
		{
			BroadcastMessage(TEXT("Verlaengerung - Goldenes Tor!"));
			PlayFXAll((int32)EBFfXKind::Beep, 1.0f, FVector::ZeroVector);
		}
		else if (E.Type == TEXT("end"))
		{
			BroadcastMessage(TEXT("Spiel beendet!"));
		}
		else if (E.Type == TEXT("go"))
		{
			PlayFXAll((int32)EBFfXKind::Go, 1.0f, FVector::ZeroVector);
		}
		else if (E.Type == TEXT("miss"))
		{
			PlayFXAll((int32)EBFfXKind::Beep, 0.5f, FVector::ZeroVector);
		}
		else if (E.Type == TEXT("hit"))
		{
			// Nur laute Treffer spielen, um Audio-Spam zu vermeiden.
			// E.Strength ist fuer beide Backends ein Impuls in Masse*uu/s:
			// Legacy direkt aus CarBallCollisions, RocketSim ueber
			// Peak-|Delta v| * BallMass in FBFSim::HandlePhysicsEvents.
			// Schwelle 20000 entspricht damit |Delta v| = 20000 / 30 = 667 uu/s;
			// harte Treffer/Supersonic liegen deutlich darueber.
			if (E.Strength > 20000.f) PlayFXAll((int32)EBFfXKind::Hit, FMath::Clamp(E.Strength / 120000.f, 0.3f, 1.f), E.Pos);
		}
		else if (E.Type == TEXT("pickup"))
		{
			PlayFXAll((int32)EBFfXKind::Pickup, 0.8f, E.Pos);
		}
	}
	if (Sim.State == EBFMatchState::Ended && bMatchRunning && !bResultsSent)
	{
		bResultsSent = true;
		for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
			if (auto* BFPC = Cast<ABFPlayerController>(PC)) BFPC->Client_ShowResults();
	}
}

void ABFGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Pad-Pulsieren auf allen Rechnern (Optik; Sichtbarkeit wird unten gesetzt).
	if (!PadVisuals.IsEmpty() && GetWorld()) BFArena::PulsePads(PadVisuals, GetWorld()->GetTimeSeconds());
	if (GetNetMode() == NM_Client) return;
	if (ABFGameState* BallState = GetGameState<ABFGameState>()) BallState->BallStyle = BFResolveBallStyle();
	// Nachlese: Spieler registrieren, die vor bOnline=true eingeloggt sind (z. B. der Host selbst).
	LobbyEnsureTimer -= DeltaSeconds;
	if (LobbyEnsureTimer <= 0.f)
	{
		LobbyEnsureTimer = 0.5f;
		if (bOnline && GS())
		{
			for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
				if (APlayerController* PC = *It)
					if (ABFPlayerState* PS = PlayerStateFor(PC))
						if (!PS->bJoinedLobby) AddLobbyPlayerFor(PS);
		}
	}
	if (!bMatchRunning || Sim.State == EBFMatchState::Idle) return;
	Accumulator += DeltaSeconds;
	const float Dt = 1.f / BFConfig::TickRate;
	while (Accumulator >= Dt)
	{
		Accumulator -= Dt;
		if (Sim.State == EBFMatchState::Idle || Sim.State == EBFMatchState::Ended) break;
		TArray<FBFInput> Inputs;
		Inputs.SetNum(Sim.Cars.Num());
		for (int32 i = 0; i < Sim.Cars.Num(); ++i)
		{
			if (bTraining)
			{
				if (i == 0) Inputs[i] = ClientInputs.IsValidIndex(i) && ClientInputValid.IsValidIndex(i) && ClientInputValid[i] ? ClientInputs[i] : FBFInput();
				continue;
			}
			if (!bOfflineBots || i == 0)
			{
				Inputs[i] = ClientInputs.IsValidIndex(i) && ClientInputValid.IsValidIndex(i) && ClientInputValid[i] ? ClientInputs[i] : FBFInput();
			}
			else
			{
				for (auto& Bot : Bots) if (Bot.Slot == i) Inputs[i] = Bot.Think(Dt, Sim, Sim.Cars[i]);
			}
		}
		// P10j: Anwendung im Sim-Schritt nur messen, wenn Eingaben wirklich
		// wirken (Playing, nicht Countdown).
		if (bMeasureNetInput && Sim.State == EBFMatchState::Playing) NoteNetInputApplied(FPlatformTime::Seconds());
		TArray<FMatchEvent> Events = Sim.Step(Dt, Inputs);
		// Replizierte Fahrzeug-/Ball-Zustaende aktualisieren
		for (int32 i = 0; i < CarActors.Num(); ++i)
		{
			int32 Slot = CarActors[i]->Slot;
			if (Sim.Cars.IsValidIndex(Slot))
			{
				const FSimCar& C = Sim.Cars[Slot];
				CarActors[i]->SetSimState(C.Pos, C.Vel, C.Rot, C.AngVel, C.Boost, C.Active, C.Grounded, C.Supersonic, C.Boosting, C.RespawnTimer);
			}
		}
		if (BallActor) BallActor->SetSimState(Sim.Ball.Pos, Sim.Ball.Vel, Sim.Ball.Rot, Sim.Ball.AngVel);
		for (int32 i = 0; i < PadVisuals.Num() && i < Sim.Pads.Num(); ++i)
			BFArena::SetPadVisible(PadVisuals[i], Sim.Pads[i].Active);
		HandleEvents(Events);
		SyncReplicatedState();
		if (Sim.State == EBFMatchState::Ended) { bMatchRunning = false; }
	}
	// Anzeige je Bild zwischen den letzten zwei Sim-Schritten; nach Matchende
	// auf dem letzten Stand stehen bleiben.
	if (GetNetMode() != NM_DedicatedServer)
	{
		const float Alpha = bMatchRunning ? Accumulator / Dt : 1.f;
		for (ABFCarActor* A : CarActors) if (IsValid(A)) A->ApplyRenderAlpha(Alpha);
		if (IsValid(BallActor)) BallActor->ApplyRenderAlpha(Alpha);
	}
}

ABFCarActor* ABFGameMode::FindCarActor(int32 Slot) const
{
	for (ABFCarActor* A : CarActors) if (IsValid(A) && A->Slot == Slot) return A;
	return nullptr;
}
ABFBallActor* ABFGameMode::FindBallActor() const { return IsValid(BallActor) ? BallActor : nullptr; }
int32 ABFGameMode::MatchStateForCamera() const
{
	if (ABFGameState* S = GS()) return S->MatchState;
	return 0;
}
int32 ABFGameMode::SlotForController(APlayerController* PC) const
{
	if (auto* PS = PlayerStateFor(PC)) return PS->Slot;
	return -1;
}
ABFPlayerState* ABFGameMode::PlayerStateFor(APlayerController* PC) const
{
	return PC ? Cast<ABFPlayerState>(PC->PlayerState) : nullptr;
}
void ABFGameMode::SetClientInput(APlayerController* PC, const FBFInput& In)
{
	int32 Slot = SlotForController(PC);
	if (Slot < 0) return;
	if (!ClientInputs.IsValidIndex(Slot)) { ClientInputs.SetNum(Slot + 1); ClientInputValid.SetNum(Slot + 1); for (int32 k = 0; k < ClientInputValid.Num(); ++k) ClientInputValid[k] = false; }
	ClientInputs[Slot] = In;
	ClientInputValid[Slot] = true;
	// P7b-NetTest: distinctive Test-Input (Pitch=0.10 Yaw=0.50 Roll=0.90) einmal
	// je Slot beweisen - so ist der Empfang hostseitig nachweisbar.
	if (!NetInputLogged.IsValidIndex(Slot)) { NetInputLogged.SetNum(Slot + 1); for (int32 k = 0; k < NetInputLogged.Num(); ++k) NetInputLogged[k] = false; }
	if (!NetInputLogged[Slot] && FMath::Abs(In.Pitch - 0.10f) < 0.02f && FMath::Abs(In.Yaw - 0.50f) < 0.02f && FMath::Abs(In.Roll - 0.90f) < 0.02f)
	{
		NetInputLogged[Slot] = true;
		UE_LOG(LogTemp, Log, TEXT("NetInputTest: Pitch=%.2f Yaw=%.2f Roll=%.2f Slot=%d"), In.Pitch, In.Yaw, In.Roll, Slot);
	}
	if (bMeasureNetInput) NoteClientInputMeasured(Slot, In);
}
void ABFGameMode::NoteClientInputMeasured(int32 Slot, const FBFInput& In)
{
	if (Slot < 0) return;
	if (!NetInputMeasures.IsValidIndex(Slot)) NetInputMeasures.SetNum(Slot + 1);
	FNetInputMeasure& M = NetInputMeasures[Slot];
	const double Now = FPlatformTime::Seconds();
	if (M.Recv == 0)
	{
		M.FirstRecv = Now;
		M.LastRecv = Now;
		M.NextLog = Now + 2.0;
	}
	else
	{
		const double Gap = Now - M.LastRecv;
		M.MaxGapAll = FMath::Max(M.MaxGapAll, Gap);
		// P10j: Eingabeabstand im laufenden Spiel (Playing) getrennt von
		// Countdown/Spielstart erfassen.
		if (Sim.State == EBFMatchState::Playing)
		{
			if (M.bHadPlayingRecv)
			{
				// MaxGap erst nach 0,5 s Playing: der Uebergang Countdown ->
				// Playing hat in den Headless-Testlaeufen einen einmaligen
				// Frame-Ruck (bleibt in MaxGapAll sichtbar).
				if (Now - M.FirstPlayingRecv >= 0.5)
				{
					const double PlayingGap = Now - M.LastPlayingRecv;
					if (PlayingGap > M.MaxGap)
					{
						M.MaxGap = PlayingGap;
						M.MaxGapAtRecv = M.Recv + 1;
					}
				}
			}
			else
			{
				M.bHadPlayingRecv = true;
				M.FirstPlayingRecv = Now;
			}
			M.LastPlayingRecv = Now;
		}
		if (In.Jump && !M.bPrevJump) ++M.JumpRises;
		if (In.Drift && !M.bPrevDrift) ++M.DriftOn;
		if (!In.Drift && M.bPrevDrift) ++M.DriftOff;
		M.LastRecv = Now;
	}
	M.bPrevJump = In.Jump;
	M.bPrevDrift = In.Drift;
	++M.Recv;
	M.bFresh = true;
	M.FreshTime = Now;
}
void ABFGameMode::NoteNetInputApplied(double Now)
{
	for (int32 Slot = 0; Slot < NetInputMeasures.Num(); ++Slot)
	{
		FNetInputMeasure& M = NetInputMeasures[Slot];
		if (M.Recv == 0) continue;
		if (Now - M.LastRecv > 0.5) continue; // Client sendet nicht mehr (getrennt)
		++M.Applied;
		const double Age = FMath::Max(0.0, Now - M.LastRecv);
		M.AgeSum += Age;
		M.AgeMax = FMath::Max(M.AgeMax, Age);
		if (M.bFresh)
		{
			const double Lat = FMath::Max(0.0, Now - M.FreshTime);
			M.ApplyLatencySum += Lat;
			M.ApplyLatencyMax = FMath::Max(M.ApplyLatencyMax, Lat);
			++M.FreshApplied;
			M.bFresh = false;
		}
		if (Now >= M.NextLog)
		{
			const double Elapsed = FMath::Max(Now - M.FirstRecv, 1e-3);
			const float Rate = (float)(M.Recv / Elapsed);
			const float ApplyAvgMs = M.FreshApplied > 0 ? (float)(M.ApplyLatencySum / M.FreshApplied) * 1000.f : 0.f;
			const float AgeAvgMs = M.Applied > 0 ? (float)(M.AgeSum / M.Applied) * 1000.f : 0.f;
			UE_LOG(LogTemp, Log, TEXT("NetInputStats: Slot=%d Recv=%d Rate=%.1f/s MaxGap=%.1fms MaxGapAt=%d MaxGapAll=%.1fms ApplyAvg=%.1fms ApplyMax=%.1fms AgeAvg=%.1fms AgeMax=%.1fms Jumps=%d DriftOn=%d DriftOff=%d Backend=%s Proto=%d"),
				Slot, M.Recv, Rate, (float)(M.MaxGap * 1000.0), M.MaxGapAtRecv, (float)(M.MaxGapAll * 1000.0), ApplyAvgMs, (float)(M.ApplyLatencyMax * 1000.0),
				AgeAvgMs, (float)(M.AgeMax * 1000.0), M.JumpRises, M.DriftOn, M.DriftOff,
				GetBFPhysicsBackend() == EBFPhysBackend::RocketSim ? TEXT("rocketsim") : TEXT("legacy"), BFConfig::ProtocolVersion);
			M.NextLog = Now + 2.0;
		}
	}
}
void ABFGameMode::SetLocalInput(int32 Slot, const FBFInput& In)
{
	if (Slot < 0) return;
	if (!ClientInputs.IsValidIndex(Slot)) { ClientInputs.SetNum(Slot + 1); ClientInputValid.SetNum(Slot + 1); for (int32 k = 0; k < ClientInputValid.Num(); ++k) ClientInputValid[k] = false; }
	ClientInputs[Slot] = In;
	ClientInputValid[Slot] = true;
}
void ABFGameMode::BroadcastMessage(const FString& Text)
{
	if (ABFGameState* S = GS()) S->Message = Text;
	for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		if (APlayerController* PC = *It)
		if (auto* BFPC = Cast<ABFPlayerController>(PC)) BFPC->Client_ShowMessage(Text);
}
