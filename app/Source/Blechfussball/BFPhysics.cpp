#include "BFPhysics.h"

EBFPhysBackend G_BFPhysicsBackend = EBFPhysBackend::RocketSim;

EBFPhysBackend BFPhysicsBackendFromValue(const FString& Value)
{
	if (Value.Equals(TEXT("legacy"), ESearchCase::IgnoreCase)) return EBFPhysBackend::Legacy;
	return EBFPhysBackend::RocketSim;
}

EBFPhysBackend BFPhysicsBackendFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		if (T.StartsWith(TEXT("physics="), ESearchCase::IgnoreCase))
		{
			const FString Value = T.Mid(8);
			if (!Value.Equals(TEXT("rocketsim"), ESearchCase::IgnoreCase)
				&& !Value.Equals(TEXT("legacy"), ESearchCase::IgnoreCase))
			{
				UE_LOG(LogTemp, Warning, TEXT("BFPhysics: Unbekannter physics-Wert '%s' - verwende RocketSim (Standard)."), *Value);
			}
			return BFPhysicsBackendFromValue(Value);
		}
	}
	return EBFPhysBackend::RocketSim;
}

EBFPhysBackend GetBFPhysicsBackend()
{
	return G_BFPhysicsBackend;
}

void SetBFPhysicsBackend(EBFPhysBackend Backend)
{
	G_BFPhysicsBackend = Backend;
}

float G_BFBallMassScale = BFConfig::BallMassScale;

float GetBFBallMassScale()
{
	return G_BFBallMassScale;
}

void SetBFBallMassScale(float Scale)
{
	G_BFBallMassScale = BFClampBallMassScale(Scale);
}

float G_BFSteerScale = BFConfig::SteerScale;

float GetBFSteerScale()
{
	return G_BFSteerScale;
}

void SetBFSteerScale(float Scale)
{
	G_BFSteerScale = BFClampSteerScale(Scale);
}

float G_BFGravityScale = BFConfig::GravityScale;

float GetBFGravityScale()
{
	return G_BFGravityScale;
}

void SetBFGravityScale(float Scale)
{
	G_BFGravityScale = BFClampGravityScale(Scale);
}

float G_BFBallHitScale = BFConfig::BallHitScale;

float GetBFBallHitScale()
{
	return G_BFBallHitScale;
}

void SetBFBallHitScale(float Scale)
{
	G_BFBallHitScale = BFClampBallHitScale(Scale);
}
