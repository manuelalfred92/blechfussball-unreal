#include "BFDebug.h"
#include "BFConfig.h"
#include "BFProfile.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/IConsoleManager.h"

TAutoConsoleVariable<int32> CVar_BFShowHitbox(
	TEXT("bf.ShowHitbox"), 0,
	TEXT("P8: 1 zeigt die aktive Kollisionsform des Autos (Komponenten: "
		 "RocketSim: versetzte Octane-Hitbox, Legacy: 118x84x36 um Pos), "
		 "die vier Octane-Raeder und Ballringe (r=91.25)."),
	ECVF_Cheat);

bool G_BFDevMode = false;
bool GetBFDevMode() { return G_BFDevMode; }
void SetBFDevMode(bool bEnabled) { G_BFDevMode = bEnabled; }
void ToggleBFDevMode() { G_BFDevMode = !G_BFDevMode; }

bool BFShowHitboxEnabled()
{
	return G_BFDevMode || CVar_BFShowHitbox.GetValueOnGameThread() != 0;
}

void BFParseShowHitboxFromCommandLine()
{
	int32 Value = 0;
	bool bFound = FParse::Value(FCommandLine::Get(), TEXT("bf.ShowHitbox="), Value);
	if (!bFound)
	{
		// Die Engine zerlegt "-bf.ShowHitbox=1" beim URL-Parsing in
		// "-bf" + ".ShowHitbox=1" (Punkt als Paket-Trenner) - dann findet
		// FParse::Value den vollen Schluessel nicht. Fallback: Substring-
		// Scan nach "ShowHitbox=<Zahl>" in der rohen Kommandozeile.
		const FString Cmd = FCommandLine::Get();
		int32 Pos = Cmd.Find(TEXT("ShowHitbox="), ESearchCase::CaseSensitive);
		if (Pos >= 0)
		{
			const FString Rest = Cmd.RightChop(Pos + FString(TEXT("ShowHitbox=")).Len());
			bFound = FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-');
			if (bFound) Value = FCString::Atoi(*Rest);
		}
	}
	if (bFound)
	{
		if (IConsoleVariable* Var = CVar_BFShowHitbox.AsVariable())
		{
			IConsoleVariable::FSetContext Ctx(ECVF_SetByGameOverride, NAME_None);
			Var->Set(*FString::FromInt(Value), Var->ResolveContext(Ctx));
		}
		UE_LOG(LogTemp, Log, TEXT("bf.ShowHitbox aus Kommandozeile: %d"), Value);
	}
}

int32 G_BFCarPivot = 1;

int32 GetBFCarPivot()
{
	return G_BFCarPivot;
}

void SetBFCarPivot(int32 Value)
{
	G_BFCarPivot = (Value == 0) ? 0 : 1;
}

int32 BFParseCarPivotFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("CarPivot="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("CarPivot=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+')))
		{
			continue;
		}
		return (FCString::Atoi(*Rest) == 0) ? 0 : 1;
	}
	return 1; // Standard P11-2
}

void BFApplyCarPivotFromCommandLine()
{
	SetBFCarPivot(BFParseCarPivotFromCommandLine(FCommandLine::Get()));
	static bool bLogged = false;
	if (!bLogged)
	{
		bLogged = true;
		UE_LOG(LogTemp, Log, TEXT("bf.CarPivot=%d"), G_BFCarPivot);
	}
}

int32 G_BFHitboxMode = BFConfig::HitboxModeDefault;

int32 GetBFHitboxMode()
{
	return G_BFHitboxMode;
}

void SetBFHitboxMode(int32 Value)
{
	// P12e: 0 = Octane (rl_nah-Standard seit P12m), 1 = grosse Sichtbox
	// (custom), 2 = formnahe Huelle (waehlbar); alles andere -> Standard 1.
	G_BFHitboxMode = (Value == 0) ? 0 : ((Value == 2) ? 2 : BFConfig::HitboxModeDefault);
}

int32 BFParseHitboxModeFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("HitboxMode="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("HitboxMode=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+')))
		{
			continue;
		}
		const int32 Parsed = FCString::Atoi(*Rest);
		return (Parsed == 0) ? 0 : ((Parsed == 2) ? 2 : 1);
	}
	return GetBFPhysicsProfileData().HitboxMode; // P12m: Profil-Standard (rl_nah 0, custom 1)
}

void BFApplyHitboxModeFromCommandLine()
{
	SetBFHitboxMode(BFParseHitboxModeFromCommandLine(FCommandLine::Get()));
	static bool bLogged = false;
	if (!bLogged)
	{
		bLogged = true;
		UE_LOG(LogTemp, Log, TEXT("bf.HitboxMode=%d"), G_BFHitboxMode);
	}
}

void BFApplyDevFrameLimit()
{
#if !UE_BUILD_SHIPPING
	float MaxFps = FParse::Param(FCommandLine::Get(), TEXT("autoshot")) ? 0.f : 60.f;
	// "MaxFPS=" statt "bf.MaxFPS=": der Punkt trennt beim URL-Parsing (s. o.).
	FParse::Value(FCommandLine::Get(), TEXT("MaxFPS="), MaxFps);
	MaxFps = (FMath::IsFinite(MaxFps) && MaxFps > 0.f) ? FMath::Clamp(MaxFps, 15.f, 1000.f) : 0.f;
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
	{
		Var->Set(MaxFps, ECVF_SetByCode);
		UE_LOG(LogTemp, Log, TEXT("bf.MaxFPS=%.0f (0 = unbegrenzt, aktiv: t.MaxFPS=%.0f)"), MaxFps, Var->GetFloat());
	}
#endif
}

void BFPaintDebugMesh(UStaticMeshComponent* C, const FLinearColor& Col)
{
	if (!C) return;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (!Base) Base = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, C->GetOwner());
	C->SetMaterial(0, D);
	// Faktor > 1: Debug-Farben auch auf Schattenseiten (Ambient) klar
	// vom Szenen-Hintergrund unterscheidbar, z. B. im Screenshot.
	D->SetVectorParameterValue(TEXT("Color"), Col * 2.2f);
	D->SetScalarParameterValue(TEXT("Roughness"), 0.5f);
}
