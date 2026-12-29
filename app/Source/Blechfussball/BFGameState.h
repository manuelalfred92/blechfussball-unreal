#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "BFGameState.generated.h"

USTRUCT(Blueprintable)
struct FBFLobbyPlayer
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() int32 Team = 0; // 0 Blau, 1 Orange
	UPROPERTY() bool bReady = false;
	UPROPERTY() bool bIsHost = false;
	UPROPERTY() bool bConnected = true;
	UPROPERTY() int32 Slot = -1;
	UPROPERTY() int32 PingMs = 0;
	UPROPERTY() uint64 PeerId = 0;
};

UCLASS()
class BLECHFUSSBALL_API ABFGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	UPROPERTY(ReplicatedUsing = OnRep_Lobby) TArray<FBFLobbyPlayer> LobbyPlayers;
	UPROPERTY(Replicated) int32 Format = 1;
	UPROPERTY(Replicated) FString SessionName = TEXT("Blechfussball Arena");
	UPROPERTY(Replicated) int32 MatchState = 0; // 0 Menue/Lobby, 1 Countdown, 2 Playing, 3 GoalPause, 4 Ended
	UPROPERTY(Replicated) float TimeLeft = 300.f;
	UPROPERTY(Replicated) float Countdown = 3.f;
	UPROPERTY(Replicated) float GoalPause = 0.f;
	UPROPERTY(Replicated) bool bOvertime = false;
	UPROPERTY(Replicated) int32 ScoreBlue = 0;
	UPROPERTY(Replicated) int32 ScoreOrange = 0;
	UPROPERTY(Replicated) int32 Winner = -1;
	UPROPERTY(Replicated) FString LastGoalText;
	UPROPERTY(Replicated) FString Message;
	UPROPERTY(Replicated) TArray<bool> PadActive;
	UPROPERTY(Replicated) int32 TrainingGoals = 0;
	UPROPERTY(Replicated) int32 TrainingAttempts = 0;
	UPROPERTY(Replicated) int32 TrainingStreak = 0;
	UPROPERTY(Replicated) int32 TrainingBestStreak = 0;
	UPROPERTY(Replicated) int32 TrainingMode = 0;
	UPROPERTY(Replicated) bool bUseRocketSim = false; // aktives Physik-Backend des Hosts (P7a)
	UPROPERTY(Replicated) bool bIsLobbyOpen = false;
	UPROPERTY(Replicated) bool bIsTraining = false;
	UPROPERTY(Replicated) bool bIsOfflineBots = false;
	UPROPERTY(Replicated) int32 BallStyle = 0; // Ball-Sichtmodell, Wahl des Hosts
	void PlayGoalSound();

	bool CanStartMatch() const;
	FBFLobbyPlayer* FindByPeer(uint64 PeerId);
	const FBFLobbyPlayer* FindByPeer(uint64 PeerId) const;
	int32 TeamCount(int32 Team) const;
	UFUNCTION() void OnRep_Lobby();
};
