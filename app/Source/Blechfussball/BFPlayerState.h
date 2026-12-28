#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "BFPlayerState.generated.h"

UCLASS()
class BLECHFUSSBALL_API ABFPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	UPROPERTY(Replicated) int32 Slot = -1;
	UPROPERTY(Replicated) int32 Team = 0;
	UPROPERTY(Replicated) bool bIsHost = false;
	UPROPERTY(Replicated) bool bLobbyReady = false;
	UPROPERTY(Replicated) bool bJoinedLobby = false;
	UPROPERTY(Replicated) uint64 PeerId = 0;
	UPROPERTY(Replicated) int32 PingMs = 0;
	UPROPERTY(Replicated) FString PlayerNameText;
	int32 CarModel = 0; // nur auf dem Host: gewaehltes Sichtmodell des Spielers
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
