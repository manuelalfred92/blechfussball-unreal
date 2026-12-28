#include "BFProfile.h"
#include "Misc/CommandLine.h"

namespace
{
	static EBFPhysicsProfile GPhysicsProfile = EBFPhysicsProfile::RLNah;

	// P12-2 Fahrtest-Feedback: FOV 80 war zu eng (RL-Standard FOV 110), Auto in Ballkamera angeschnitten.
	// P12m (Nutzerfeedback: Ballkontakt nicht wie RL): rl_nah nutzt wieder die
	// Octane-Hitbox (Modus 0) - die formnahe Huelle (Modus 2) traf den Ball an
	// der niedrigen Nase zu tief und schleuderte ihn zu steil nach oben.
	// Die Huelle bleibt per -bf.HitboxMode=2 waehlbar.
	const FBFPhysicsProfileData ProfileRLNah = { EBFPhysicsProfile::RLNah, TEXT("rl_nah"), 0, 0.7f, 270.f, 110.f, 110.f };
	const FBFPhysicsProfileData ProfileCustom = { EBFPhysicsProfile::Custom, TEXT("custom"), 1, 1.1f, 650.f, 303.6f, 80.5f };
}

EBFPhysicsProfile GetBFPhysicsProfile()
{
	return GPhysicsProfile;
}

void SetBFPhysicsProfile(EBFPhysicsProfile Profile)
{
	GPhysicsProfile = (Profile == EBFPhysicsProfile::Custom) ? EBFPhysicsProfile::Custom : EBFPhysicsProfile::RLNah;
}

const FBFPhysicsProfileData& GetBFPhysicsProfileData()
{
	return (GPhysicsProfile == EBFPhysicsProfile::Custom) ? ProfileCustom : ProfileRLNah;
}

FString BFPhysicsProfileName(EBFPhysicsProfile Profile)
{
	return (Profile == EBFPhysicsProfile::Custom) ? FString(TEXT("custom")) : FString(TEXT("rl_nah"));
}

EBFPhysicsProfile BFParsePhysicsProfileFromCommandLine(const FString& CommandLine, bool* bOutUnknown)
{
	if (bOutUnknown) *bOutUnknown = false;
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("Profile="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("Profile=")).Len());
		if (Rest.IsEmpty()) continue;
		if (Rest.Equals(TEXT("rl_nah"), ESearchCase::IgnoreCase)) return EBFPhysicsProfile::RLNah;
		if (Rest.Equals(TEXT("custom"), ESearchCase::IgnoreCase)) return EBFPhysicsProfile::Custom;
		if (bOutUnknown) *bOutUnknown = true;
		UE_LOG(LogTemp, Warning, TEXT("bf.Profile: unbekannter Wert '%s' - Standard rl_nah"), *Rest);
		return EBFPhysicsProfile::RLNah;
	}
	return EBFPhysicsProfile::RLNah; // Standard
}

void BFApplyPhysicsProfileFromCommandLine()
{
	SetBFPhysicsProfile(BFParsePhysicsProfileFromCommandLine(FCommandLine::Get()));
	static bool bLogged = false;
	if (!bLogged)
	{
		bLogged = true;
		UE_LOG(LogTemp, Log, TEXT("bf.Profile=%s"), *BFPhysicsProfileName(GetBFPhysicsProfile()));
	}
}
