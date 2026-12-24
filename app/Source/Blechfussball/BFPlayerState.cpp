#include "BFPlayerState.h"
#include "Net/UnrealNetwork.h"

void ABFPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFPlayerState, Slot);
	DOREPLIFETIME(ABFPlayerState, Team);
	DOREPLIFETIME(ABFPlayerState, bIsHost);
	DOREPLIFETIME(ABFPlayerState, bLobbyReady);
	DOREPLIFETIME(ABFPlayerState, bJoinedLobby);
	DOREPLIFETIME(ABFPlayerState, PeerId);
	DOREPLIFETIME(ABFPlayerState, PingMs);
	DOREPLIFETIME(ABFPlayerState, PlayerNameText);
}
