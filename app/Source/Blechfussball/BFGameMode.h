#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BFSim.h"
#include "BFArena.h"
#include "BFBot.h"
#include "BFGameState.h"
#include "BFGameMode.generated.h"

// Host-Übergabe über ServerTravel (Globals werden vor dem Travel gesetzt).
extern bool G_BFHostPending;
extern FString G_BFHostSession;
extern int32 G_BFHostFormat;
extern FString G_BFHostPassword;
extern int32 G_BFHostPort;
extern bool G_BFJoinPending;
extern FString G_BFJoinName;
extern FString G_BFJoinPassword;
// Vom Server gesetzt, wenn der Beitritt z.B. am Passwort scheitert (ueberlebt Travel, da global).
extern bool G_BFJoinRejected;

class ABFGameState; class ABFPlayerState; class ABFCarActor; class ABFBallActor;

UCLASS()
class BLECHFUSSBALL_API ABFGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ABFGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* ExitingPlayer) override;

	int32 MatchStateForCamera() const;
	int32 LobbyPlayerCount() const { ABFGameState* S = GS(); return S ? S->LobbyPlayers.Num() : -1; }
	bool IsOnlineLobby() const { return bOnline; }
	bool IsTrainingMode() const { return bTraining; }
	bool IsBotMode() const { return bOfflineBots; }
	const FBFSim& GetSim() const { return Sim; }
	ABFCarActor* FindCarActor(int32 Slot) const;
	ABFBallActor* FindBallActor() const;
	int32 SlotForController(APlayerController* PC) const;
	ABFPlayerState* PlayerStateFor(APlayerController* PC) const;

	void InitListeningLobby(const FString& Session, int32 Format, const FString& Password, int32 Port);
	void JoinLobby(APlayerController* PC, const FString& Name, const FString& Password, int32 ProtocolVersion = BFConfig::ProtocolVersion);
	void SetReady(APlayerController* PC, bool Ready);
	void SwitchTeam(APlayerController* PC);
	void SetFormat(int32 Format);
	void StartMatch();
	void KickSlot(int32 Slot);
	void Rematch();
	void ReturnToLobby();
	void SetClientInput(APlayerController* PC, const FBFInput& In);
	void SetLocalInput(int32 Slot, const FBFInput& In);
	void StartOfflineBotMatch(int32 Format, int32 Diff);
	void StartOfflineTraining(int32 Mode);
	void ResetTrainingBall();
	void ResetTrainingCar();
	// P15b: feste Stellung fuer -autoshot -bf.ShotWall=<1..4> (nur Training).
	void DebugPlaceForShot(int32 Slot, const FVector& CarPos, const FQuat& CarRot, const FVector& BallPos);
	void BroadcastMessage(const FString& Text);

private:
	FBFSim Sim;
	TArray<ABFCarActor*> CarActors;
	ABFBallActor* BallActor = nullptr;
	TArray<FBFPadVisual> PadVisuals;
	bool bArenaBuilt = false;
	bool bOnline = false;
	bool bTraining = false;
	bool bOfflineBots = false;
	bool bMatchRunning = false;
	bool bResultsSent = false;
	int32 Difficulty = 1;
	int32 PendingPort = 7777;
	FString PendingPassword;
	uint64 NextPeerId = 1;
	float Accumulator = 0.f;
	float LobbyEnsureTimer = 0.f;
	TArray<FBFInput> ClientInputs;
	TArray<bool> ClientInputValid;
	TArray<bool> NetInputLogged; // P7b-NetTest: distinctive Input je Slot einmal melden
	// P10j: Messung des Client-Eingabepfads auf dem Host (nur -netmatch,
	// reine Diagnose; keine Physik-/Netzaenderung).
	struct FNetInputMeasure
	{
		int32 Recv = 0;            // empfangene Eingabe-RPCs
		double FirstRecv = 0.0;
		double LastRecv = 0.0;
		double MaxGapAll = 0.0;    // groesster Abstand seit erstem Empfang (s, inkl. Countdown/Start)
		double MaxGap = 0.0;       // groesster Abstand zwischen zwei Empfaengen in Playing (s)
		int32 MaxGapAtRecv = 0;    // Recv-Nummer, bei der MaxGap auftrat
		bool bHadPlayingRecv = false;
		double FirstPlayingRecv = 0.0;
		double LastPlayingRecv = 0.0;
		bool bFresh = false;       // seit dem letzten Sim-Schritt neu empfangen
		double FreshTime = 0.0;
		int32 FreshApplied = 0;
		double ApplyLatencySum = 0.0; // Empfang -> erster anwendender Sim-Schritt (s)
		double ApplyLatencyMax = 0.0;
		int32 Applied = 0;         // Sim-Schritte mit diesem Eingang
		double AgeSum = 0.0;       // Alter des angewandten Eingangs (s)
		double AgeMax = 0.0;
		int32 JumpRises = 0;       // Flanken im empfangenen Zustand
		int32 DriftOn = 0;
		int32 DriftOff = 0;
		bool bPrevJump = false;
		bool bPrevDrift = false;
		double NextLog = 0.0;
	};
	TArray<FNetInputMeasure> NetInputMeasures; // je Slot; nur mit -netmatch gefuellt
	bool bMeasureNetInput = false;
	void NoteClientInputMeasured(int32 Slot, const FBFInput& In);
	void NoteNetInputApplied(double Now);
	TArray<BFBotAI> Bots;

	ABFGameState* GS() const;
	void AddLobbyPlayerFor(ABFPlayerState* PS);
	void RemoveLobbyPlayerFor(APlayerController* PC);
	void BuildArenaOnce();
	TArray<int32> MatchModels; // Automodell je Slot des laufenden Matches
	void ResolveMatchModels(int32 Format); // vor Sim.Setup: Modelle und Hitbox-Klassen
	void SpawnMatchActors();
	void SyncReplicatedState();
	void HandleEvents(const TArray<FMatchEvent>& Events);
	void SetupBots(int32 Format);
	void CleanupActors();
};
