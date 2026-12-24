#pragma once
#include "CoreMinimal.h"
#include "BFSim.h"

class BFBotAI
{
public:
	int32 Slot = 0;
	int32 Team = 0;
	int32 Difficulty = 1;
	float DecideTimer = 0.f;
	FVector Target = FVector::ZeroVector;
	float JumpCd = 0.f;
	float BoostHold = 0.f;
	void Setup(int32 InSlot, int32 InTeam, int32 InDifficulty);
	FBFInput Think(float Dt, const FBFSim& Sim, const FSimCar& Car);
};
