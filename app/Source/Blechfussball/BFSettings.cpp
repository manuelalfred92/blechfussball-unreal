#include "BFSettings.h"
#include "BFProfile.h"
#include "Misc/FileHelper.h"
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
			else if (Key == TEXT("Sensitivity")) Sensitivity = ToF(Value);
			else if (Key == TEXT("Profile")) { Profile = Value; bProfileSeen = true; }
			else if (Key == TEXT("CameraRev")) CameraRev = FCString::Atoi(*Value);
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
	FString Text = FString::Printf(TEXT("PlayerName=%s\nMasterVolume=%0.3f\nSfxVolume=%0.3f\nMusicVolume=%0.3f\nMuted=%s\nCameraDistance=%0.1f\nCameraHeight=%0.1f\nCameraFov=%0.1f\nCameraAngle=%0.1f\nSensitivity=%0.3f\nProfile=%s\nCameraRev=%d\n"),
		*PlayerName, MasterVolume, SfxVolume, MusicVolume,
		bMuted ? TEXT("1") : TEXT("0"), CameraDistance, CameraHeight, CameraFov, CameraAngle, Sensitivity, *Profile, BFCameraDefaultsRev);
	FFileHelper::SaveStringToFile(Text, *SettingsPath());
}
