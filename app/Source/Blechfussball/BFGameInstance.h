#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "BFGameInstance.generated.h"

// Von UBFGameInstance::Init gesetzt, bevor die Engine die Startkarte waehlt.
// UGameInstance::StartGameInstance() nimmt sonst das erste Token ohne
// fuehrendes '-' als Karten-Ueberschreibung: bei
//   Blechfussball --screenshot "C:\...\screenshot.png"
// waere der Pfad als Karte geladen worden. Daher wird das Flag hier aus
// der Kommandozeile entfernt und der Pfad global gespeichert.
extern BLECHFUSSBALL_API FString G_BFScreenshotPath;
extern BLECHFUSSBALL_API bool G_BFScreenshotRequested;
extern BLECHFUSSBALL_API FString G_BFSelfTestPath;
extern BLECHFUSSBALL_API bool G_BFSelfTestRequested;

UCLASS()
class BLECHFUSSBALL_API UBFGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
};
