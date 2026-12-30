#include "BFSettings.h"
#include "BFProfile.h"
#include "BFCarCatalog.h"
#include "BFGraphics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

BFSettingsData G_BFSettings;

static FString SettingsPath() { return FPaths::ProjectSavedDir() / TEXT("blechfussball_settings.txt"); }

static float ToF(const FString& S) { float V = 0.f; LexFromString(V, *S); return V; }

// P12-2: Revision der Profil-Kamera-Defaults (2: rl_nah FOV 110 statt 80).
// Aeltere/fehlende Revision -> Kamera einmalig auf Profil-Defaults setzen.
static constexpr int32 BFCameraDefaultsRev = 2;

void BFSettingsData::Load()
{
	bool bProfileSeen = false;
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *SettingsPath()))
	{
		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), false);
		for (const FString& Line : Lines)
		{
			FString Key, Value;
			if (!Line.Split(TEXT("="), &Key, &Value)) continue;
			Key = Key.TrimStartAndEnd(); Value = Value.TrimStartAndEnd();
			if (Key == TEXT("PlayerName")) PlayerName = Value;
			else if (Key == TEXT("MasterVolume")) MasterVolume = ToF(Value);
			else if (Key == TEXT("SfxVolume")) SfxVolume = ToF(Value);
			else if (Key == TEXT("MusicVolume")) MusicVolume = ToF(Value);
			else if (Key == TEXT("Muted")) bMuted = (Value == TEXT("1"));
			else if (Key == TEXT("CameraDistance")) CameraDistance = ToF(Value);
			else if (Key == TEXT("CameraHeight")) CameraHeight = ToF(Value);
			else if (Key == TEXT("CameraFov")) CameraFov = ToF(Value);
			else if (Key == TEXT("CameraAngle")) CameraAngle = FMath::Clamp(ToF(Value), -15.f, 15.f);
			else if (Key == TEXT("CameraStiffness")) CameraStiffness = FMath::Clamp(ToF(Value), 0.f, 1.f);
			else if (Key == TEXT("CameraSwivelSpeed")) CameraSwivelSpeed = FMath::Clamp(ToF(Value), 1.f, 10.f);
			else if (Key == TEXT("CameraTransitionSpeed")) CameraTransitionSpeed = FMath::Clamp(ToF(Value), 1.f, 2.f);
			else if (Key == TEXT("CameraShake")) bCameraShake = (Value == TEXT("1"));
			else if (Key == TEXT("Sensitivity")) Sensitivity = ToF(Value);
			else if (Key == TEXT("BallStyle")) BallStyle = FMath::Clamp(FCString::Atoi(*Value), 0, 1);
			else if (Key == TEXT("ScreenRes")) ScreenRes = BFGraphics::ClampStoredResolution(FCString::Atoi(*Value));
			else if (Key == TEXT("FpsLimit")) FpsLimit = BFGraphics::ClampFpsLimit(FCString::Atoi(*Value));
			else if (Key == TEXT("TsrStage")) TsrStage = BFGraphics::ClampTsrStage(FCString::Atoi(*Value));
			else if (Key == TEXT("DetailLevel")) DetailLevel = BFGraphics::ClampDetail(FCString::Atoi(*Value));
			else if (Key == TEXT("RayTracing")) RayTracing = BFGraphics::ClampRayTracing(FCString::Atoi(*Value));
			else if (Key == TEXT("NameTagScale")) NameTagScale = BFClampNameTagScale(ToF(Value));
			else if (Key == TEXT("Demolition")) bDemolition = (Value == TEXT("1"));
			else if (Key == TEXT("Profile")) { Profile = Value; bProfileSeen = true; }
			else if (Key == TEXT("CameraRev")) CameraRev = FCString::Atoi(*Value);
			else if (Key == TEXT("NightMode")) bNightMode = (Value == TEXT("1"));
			else if (Key == TEXT("CarModel")) CarModel = BFClampCarModel(FCString::Atoi(*Value));
			else if (Key.StartsWith(TEXT("Key."), ESearchCase::CaseSensitive)) BFApplyKeyBindingLine(Key, Value, KeyBindings);
		}
	}
	// P12-Migration: fehlende/abweichende Profile-Zeile oder veraltete
	// Kamera-Default-Revision -> Kamera auf Profil-Defaults setzen und
	// speichern. Andere Felder (PlayerName, Volumes, ...) bleiben erhalten.
	const FString ActiveName = BFPhysicsProfileName(GetBFPhysicsProfile());
	if (!bProfileSeen || !Profile.Equals(ActiveName, ESearchCase::IgnoreCase) || CameraRev != BFCameraDefaultsRev)
	{
		const FBFPhysicsProfileData& PD = GetBFPhysicsProfileData();
		CameraDistance = PD.CameraDistance;
		CameraHeight = PD.CameraHeight;
		CameraFov = PD.CameraFov;
		CameraAngle = 0.f;
		Profile = ActiveName;
		CameraRev = BFCameraDefaultsRev;
		Save();
	}
}
void BFSettingsData::Save() const
{
	FString Text = FString::Printf(TEXT("PlayerName=%s\nMasterVolume=%0.3f\nSfxVolume=%0.3f\nMusicVolume=%0.3f\nMuted=%s\nCameraDistance=%0.1f\nCameraHeight=%0.1f\nCameraFov=%0.1f\nCameraAngle=%0.1f\nSensitivity=%0.3f\nProfile=%s\nCameraRev=%d\nNightMode=%d\n"),
		*PlayerName, MasterVolume, SfxVolume, MusicVolume,
		bMuted ? TEXT("1") : TEXT("0"), CameraDistance, CameraHeight, CameraFov, CameraAngle, Sensitivity, *Profile, BFCameraDefaultsRev, bNightMode ? 1 : 0);
	Text += FString::Printf(TEXT("CameraStiffness=%0.2f\nCameraSwivelSpeed=%0.1f\nCameraTransitionSpeed=%0.1f\nCameraShake=%d\n"),
		CameraStiffness, CameraSwivelSpeed, CameraTransitionSpeed, bCameraShake ? 1 : 0);
	Text += FString::Printf(TEXT("CarModel=%d\n"), CarModel);
	Text += FString::Printf(TEXT("BallStyle=%d\n"), BallStyle);
	Text += FString::Printf(TEXT("ScreenRes=%d\nFpsLimit=%d\nTsrStage=%d\nDetailLevel=%d\nRayTracing=%d\n"), ScreenRes, FpsLimit, TsrStage, DetailLevel, RayTracing);
	Text += FString::Printf(TEXT("NameTagScale=%0.2f\n"), BFClampNameTagScale(NameTagScale));
	Text += FString::Printf(TEXT("Demolition=%d\n"), bDemolition ? 1 : 0);
	Text += BFSerializeKeyBindings(KeyBindings);
	FFileHelper::SaveStringToFile(Text, *SettingsPath());
}

int32 BFParseNightModeFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("Night="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("Night=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+')))
		{
			continue;
		}
		return FCString::Atoi(*Rest) != 0 ? 1 : 0;
	}
	return -1;
}

bool BFResolveNightModeValue(int32 CommandLineNight, bool bAutoShot, bool bSavedNight)
{
	if (CommandLineNight >= 0) return CommandLineNight != 0;
	if (bAutoShot) return false;
	return bSavedNight;
}

bool BFResolveNightMode()
{
	const FString Cmd = FCommandLine::Get();
	return BFResolveNightModeValue(BFParseNightModeFromCommandLine(Cmd), FParse::Param(*Cmd, TEXT("autoshot")), G_BFSettings.bNightMode);
}

int32 BFResolveBallStyle()
{
	int32 Style = G_BFSettings.BallStyle;
	FParse::Value(FCommandLine::Get(), TEXT("bf.Ball="), Style);
	return FMath::Clamp(Style, 0, 1);
}

int32 BFResolveCarModel()
{
	int32 Model = G_BFSettings.CarModel;
	FParse::Value(FCommandLine::Get(), TEXT("bf.Car="), Model);
	return BFClampCarModel(Model);
}
