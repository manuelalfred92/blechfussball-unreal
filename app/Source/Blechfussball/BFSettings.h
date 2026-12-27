#pragma once
#include "CoreMinimal.h"

struct BFSettingsData
{
	FString PlayerName = TEXT("Spieler");
	float MasterVolume = 0.8f;
	float SfxVolume = 0.8f;
	float MusicVolume = 0.5f;
	bool bMuted = false;
	float CameraDistance = 270.f;
	float CameraHeight = 110.f;
	float CameraFov = 110.f;
	// Kamerawinkel in Grad: 0 = bisherige Sicht, positiv = Kamera blickt
	// steiler nach unten (mehr Auto/Boden), negativ = flacher (mehr Feld).
	float CameraAngle = 0.f;
	FString Profile = TEXT("rl_nah");
	int32 CameraRev = 0; // P12-2: Merker der Profil-Kamera-Defaults (Migration)
	float Sensitivity = 1.0f;
	void Load();
	void Save() const;
};
extern BFSettingsData G_BFSettings;
