#include "BFGameState.h"
#include "Net/UnrealNetwork.h"
#include "BFPlayerController.h"
#include "BFAudio.h"
#include "Kismet/GameplayStatics.h"

void ABFGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFGameState, LobbyPlayers);
	DOREPLIFETIME(ABFGameState, Format);
	DOREPLIFETIME(ABFGameState, SessionName);
	DOREPLIFETIME(ABFGameState, MatchState);
	DOREPLIFETIME(ABFGameState, TimeLeft);
	DOREPLIFETIME(ABFGameState, Countdown);
	DOREPLIFETIME(ABFGameState, GoalPause);
	DOREPLIFETIME(ABFGameState, bOvertime);
	DOREPLIFETIME(ABFGameState, ScoreBlue);
	DOREPLIFETIME(ABFGameState, ScoreOrange);
	DOREPLIFETIME(ABFGameState, Winner);
	DOREPLIFETIME(ABFGameState, LastGoalText);
	DOREPLIFETIME(ABFGameState, Message);
	DOREPLIFETIME(ABFGameState, PadActive);
	DOREPLIFETIME(ABFGameState, TrainingGoals);
	DOREPLIFETIME(ABFGameState, TrainingAttempts);
	DOREPLIFETIME(ABFGameState, TrainingStreak);
	DOREPLIFETIME(ABFGameState, TrainingBestStreak);
	DOREPLIFETIME(ABFGameState, TrainingMode);
	DOREPLIFETIME(ABFGameState, bUseRocketSim);
	DOREPLIFETIME(ABFGameState, bIsLobbyOpen);
	DOREPLIFETIME(ABFGameState, bIsTraining);
	DOREPLIFETIME(ABFGameState, bIsOfflineBots);
	DOREPLIFETIME(ABFGameState, BallStyle);
}

bool ABFGameState::CanStartMatch() const
{
	if (LobbyPlayers.Num() != Format * 2) return false;
	if (TeamCount(0) != Format || TeamCount(1) != Format) return false;
	for (const auto& P : LobbyPlayers) if (!P.bConnected || !P.bReady) return false;
	return true;
}

FBFLobbyPlayer* ABFGameState::FindByPeer(uint64 PeerId)
{
	for (auto& P : LobbyPlayers) if (P.PeerId == PeerId) return &P;
	return nullptr;
}
const FBFLobbyPlayer* ABFGameState::FindByPeer(uint64 PeerId) const
{
	for (const auto& P : LobbyPlayers) if (P.PeerId == PeerId) return &P;
	return nullptr;
}
int32 ABFGameState::TeamCount(int32 Team) const
{
	int32 N = 0;
	for (const auto& P : LobbyPlayers) if (P.Team == Team) ++N;
	return N;
}
void ABFGameState::OnRep_Lobby()
{
	// Lobby-UI wird per Tick-Refresh aus dem replizierten LobbyPlayers-Array neu aufgebaut.
}

void ABFGameState::PlayGoalSound()
{
	// Local playback only: every machine plays the goal sound for its own player.
	if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;
	if (auto* BFPC = Cast<ABFPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		BFPC->PlayProceduralSound(EBFfXKind::Goal, 1.0f, FVector::ZeroVector);
	}
}

