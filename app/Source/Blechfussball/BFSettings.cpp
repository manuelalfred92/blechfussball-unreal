#include "BFSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

BFSettingsData G_BFSettings;

static FString SettingsPath() { return FPaths::ProjectSavedDir() / TEXT("blechfussball_settings.txt"); }

static float ToF(const FString& S) { float V = 0.f; LexFromString(V, *S); return V; }

void BFSettingsData::Load()
{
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
			else if (Key == TEXT("Sensitivity")) Sensitivity = ToF(Value);
		}
	}
}
void BFSettingsData::Save() const
{
	FString Text = FString::Printf(TEXT("PlayerName=%s\nMasterVolume=%0.3f\nSfxVolume=%0.3f\nMusicVolume=%0.3f\nMuted=%s\nCameraDistance=%0.1f\nCameraHeight=%0.1f\nCameraFov=%0.1f\nSensitivity=%0.3f\n"),
		*PlayerName, MasterVolume, SfxVolume, MusicVolume,
		bMuted ? TEXT("1") : TEXT("0"), CameraDistance, CameraHeight, CameraFov, Sensitivity);
	FFileHelper::SaveStringToFile(Text, *SettingsPath());
}
