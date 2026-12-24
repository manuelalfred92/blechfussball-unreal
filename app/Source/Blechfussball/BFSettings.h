#pragma once
#include "CoreMinimal.h"

struct BFSettingsData
{
	FString PlayerName = TEXT("Spieler");
	float MasterVolume = 0.8f;
	float SfxVolume = 0.8f;
	float MusicVolume = 0.5f;
	bool bMuted = false;
	float CameraDistance = 650.f;
	float CameraHeight = 260.f;
	float CameraFov = 75.f;
	float Sensitivity = 1.0f;
	void Load();
	void Save() const;
};
extern BFSettingsData G_BFSettings;
