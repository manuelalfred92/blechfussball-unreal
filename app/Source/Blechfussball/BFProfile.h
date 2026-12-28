#pragma once
#include "CoreMinimal.h"

// P12: Physik-/Ansicht-Profile. rl_nah ist der neue Standard (P12m: Octane-
// Hitbox + Octane-Traegheit wie RL, Sichtmodell x0,7, Kamera 270/110/110);
// custom ist der bisherige Zustand (Sichtmodell x1,1, grosse Ein-Box-Hitbox,
// Kamera 650/303,6/80,5). Die formnahe Huelle (Modus 2) bleibt per
// -bf.HitboxMode=2 waehlbar.
// Die Physik-Skalierungen bleiben in beiden Profilen RL-Standard
// (Ballmasse 30, Schwerkraft -650, Rueckprall 0,6, BallHitScale/SteerScale/
// GravityScale 1,0) - sie werden nicht per Profil geaendert.
enum class EBFPhysicsProfile : uint8
{
	RLNah = 0,
	Custom = 1
};

struct FBFPhysicsProfileData
{
	EBFPhysicsProfile Profile;
	FString Name;
	int32 HitboxMode;       // 0 = Octane (rl_nah), 1 = grosse Sichtbox (custom), 2 = formnahe Huelle (waehlbar)
	float CarVisualScale;   // Sichtmodell-Skalierung
	float CameraDistance;
	float CameraHeight;
	float CameraFov;
};

BLECHFUSSBALL_API EBFPhysicsProfile GetBFPhysicsProfile();
BLECHFUSSBALL_API void SetBFPhysicsProfile(EBFPhysicsProfile Profile);
BLECHFUSSBALL_API const FBFPhysicsProfileData& GetBFPhysicsProfileData();
BLECHFUSSBALL_API FString BFPhysicsProfileName(EBFPhysicsProfile Profile);
// Token-genau wie die Parser in BFPhysics.h/BFDebug.cpp: "-bf.Profile=<wert>"
// (auch URL-Fragment "-bf .Profile=..." und nacktes "Profile="); fehlend ->
// RLNah; unbekannt -> RLNah + UE_LOG-Warning (mit Wert), bOutUnknown=true.
BLECHFUSSBALL_API EBFPhysicsProfile BFParsePhysicsProfileFromCommandLine(const FString& CommandLine, bool* bOutUnknown = nullptr);
// Aus FCommandLine::Get() setzen und einmal loggen (bf.Profile=%s).
BLECHFUSSBALL_API void BFApplyPhysicsProfileFromCommandLine();
