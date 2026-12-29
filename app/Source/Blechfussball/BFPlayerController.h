#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BFSim.h"
#include "BFInputCadence.h"
#include "BFArena.h"
#include "BFScreenshotProbe.h"
#include "Components/BFAudioComponent.h"
#include "BFPlayerController.generated.h"

class UBFMenuWidget; class UBFBFHudWidget; class ABFCarActor; class ABFBallActor; class ABFGameMode;

UCLASS()
class BLECHFUSSBALL_API ABFPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ABFPlayerController();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupInputComponent() override;
	UPROPERTY() UBFMenuWidget* MenuWidget = nullptr;
	UPROPERTY() UBFBFHudWidget* HudWidget = nullptr;
	ABFGameMode* BFGameMode() const;
	ABFCarActor* LocalCar() const;
	ABFBallActor* LocalBall() const;
	void BuildUI();
	void ShowMainMenu();
	void RefreshLobbyUI();
	// Aktionen aus den Menues
	void StartHosting();
	void StartJoining();
	void StartBotMatch();
	void StartTraining();
	void LeaveToMenu();
	// "Spiel beenden" im Hauptmenue: beendet das Spiel (zuvor rief der Button
	// faelschlich LeaveToMenu() auf und blieb im Hauptmenue wirkungslos).
	void QuitFromMenu();
	void RequestStartMatch();
	void RequestReady();
	void RequestSwitchTeam();
	void RequestKick();
	void RequestSetFormat(int32 Format);
	void Rematch();
	void ReturnToLobby();
	void TogglePause();
	void ApplyArenaLighting();
	// Issue #3: geaenderte Namensschild-Groesse sofort auf alle Autos anwenden.
	void ApplyNameTagScale();
	void EnsureClientArena();
	void ToggleBallCam();
	void TogglePlayerList();
	void ResetBallTraining();
	void ResetCarTraining();
	FBFInput PollInput();
	// P16: rechter Stick (nach Deadzone) schwenkt die Kamera; X rechts, Y hoch.
	FVector2D CameraStick() const;
	bool IsSelfTest() const { return bSelfTest; }
	bool IsScreenshot() const { return bScreenshot; }
	FString ScreenshotPath;
	FString SelfTestPath;
	bool bSelfTest = false;
	bool bScreenshot = false;
	bool bAutoShot = false; // -autoshot: BFScreenshotProbe (G0), ohne Flag inaktiv
	BFScreenshotProbe AutoShotProbe;
	bool bAutoBot = false;
	bool bAutoTrain = false;
	bool bAutoHost = false;
	bool bAutoJoin = false;
	bool bNetMatch = false; // -netmatch: Ready -> Match-Start -> Input/SimRot-Nachweis
	bool bNetMatchReadySent = false;
	bool bNetMatchStarted = false;
	float NetMatchTimer = -1.f;
	bool bNetMatchRotSeen = false;
	FQuat NetMatchFirstRot = FQuat::Identity;
	bool bNetMatchRotLogged = false;
	// P9 (P7b-Review Fund 6): 3D-Nachweis - groesstes |Fwd.Z| der replizierten SimRot.
	float NetMatchFwdZMax = 0.f;
	// P10j: Netzmessung im NetMatch-Test (Senderate Client, Replikationsrate
	// der SimPos/SimRot des eigenen Autos; reine Diagnose).
	int32 NetMatchSends = 0;
	double NetMatchFirstSend = 0.0;
	double NetMatchLastSend = 0.0;
	double NetMatchMaxSendGap = 0.0;
	bool bNetMatchRepSeen = false;
	int32 NetMatchRepUpdates = 0;
	double NetMatchFirstRepTime = 0.0;
	double NetMatchLastRepTime = 0.0;
	double NetMatchMaxRepGap = 0.0;
	FVector NetMatchLastRepPos = FVector::ZeroVector;
	FQuat NetMatchLastRepRot = FQuat::Identity;
	int32 AutoHostPort = 7777;
	FString AutoHostPassword;
	FString AutoJoinAddress = TEXT("127.0.0.1");
	int32 AutoJoinPort = 7777;
	FString AutoJoinPassword;
	int32 AutoJoinProtocolVersion = BFConfig::ProtocolVersion; // -AutoJoinProtocolVersion= (Test mit Alt-Version)
	int32 AutoFormat = 1;
	int32 AutoDifficulty = 1;
	int32 AutoTrainMode = 0;
	int32 AutoFrame = 0;
	int32 SelfTestFrame = 0;
	bool bSelfTestDone = false;
	bool bPauseOpen = false;
	bool bBallCam = true;
	float CamDistance = 650.f;
	float CamHeight = 260.f;
	float CamFov = 75.f;
	float CamAngle = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	UBFAudioComponent* AudioComponent;

	void PlayProceduralSound(EBFfXKind FxKind, float Strength = 1.0f, FVector Location = FVector::ZeroVector);
private:
	// P10c: Poll jeden Tick, Senden mit 1/BFConfig::TickRate (60 Hz),
	// Jump-Flanken-Latch zwischen Sends (siehe BFInputCadence.h).
	FBFInputCadence InputCadence;
	FBFInput CachedInput; // neuester abgetasteter Zustand, je Tick aktualisiert
	float PingTimer = 0.f;
	TArray<FBFPadVisual> ClientPadVisuals;
	UWorld* ClientArenaWorld = nullptr;
	bool bClientArenaBuilt = false;
	float PingSentTime = 0.f;
	float JoinElapsed = 0.f;
	float LobbyHoldTimer = -1.f;
	float RejectHoldTimer = -1.f;
	float AutoElapsed = 0.f;
	bool bScreenshotDone = false;
	bool bScreenshotExit = false; // --screenshot <file>: capture after 120 frames, then exit
	int32 ScreenshotFrames = 0;
	bool bScreenshotRequested = false;
	int32 ScreenshotFramesSinceRequest = 0;
	bool bScreenshotWindowAdjusted = false;
	bool bProbeWritten = false;
	bool bAutoJoinFinished = false;
	// --self-test <file.json>: Bot-Match starten, Spieler scriptgesteuert
	// fahren/sprinten/springen, aus dem Spielzustand messen, JSON schreiben, exit.
	bool bSelfTestExit = false;
	bool bSelfTestStarted = false; // Bot-Match wurde gestartet
	bool bSelfTestRecording = false; // Match laeuft (MatchState==Playing), Phasen laufen
	bool bSelfTestFinished = false;
	float SelfTestElapsed = 0.f;
	float SelfTestPhaseTime = 0.f;
	int32 SelfTestPhase = 0; // 0 Geradeaus, 1 Lenken, 2 Boost, 3 Springen
	FVector SelfTestStartPos = FVector::ZeroVector;
	float SelfTestStartBoost = 0.f;
	float SelfTestMaxDist = 0.f;
	float SelfTestMaxSpeed = 0.f;
	bool bSelfTestBoostObserved = false;
	bool bSelfTestAirborneObserved = false;
	bool bPrevPauseKey = false;
	bool bPrevTabKey = false;
	bool bPrevCamKey = false;
	bool bPrevResetBallKey = false;
	bool bPrevResetCarKey = false;
	// Tastenbelegung: im vorigen Tick wurde eine Taste im Menue aufgenommen.
	// Dann keine Sondertasten ausloesen und die Vorzustaende nachfuehren.
	bool bPrevCapturingKey = false;
	void SendInput(const FBFInput& In); // nutzt den gecachten, je Tick gepollten Zustand
	void ParseScreenshotCommandLine();
	void ParseSelfTestCommandLine();
	void ApplyScreenshotWindowMode();
	bool ScreenshotFileReady() const;
	void DoScreenshotCapture();
	void TickSelfTest(float DeltaSeconds);
	void FinishSelfTest();
	void RunSelfTest();
public:
	UFUNCTION(Server, Reliable) void Server_JoinLobby(const FString& InName, const FString& InPassword, int32 ProtocolVersion);
	UFUNCTION(Server, Reliable) void Server_SetReady(bool bReady);
	UFUNCTION(Server, Reliable) void Server_SetCarModel(int32 Model);
	UFUNCTION(Server, Reliable) void Server_SwitchTeam();
	UFUNCTION(Server, Reliable) void Server_SetFormat(int32 Format);
	UFUNCTION(Server, Reliable) void Server_StartMatch();
	UFUNCTION(Server, Reliable) void Server_KickSlot(int32 Slot);
	UFUNCTION(Server, Reliable) void Server_Rematch();
	UFUNCTION(Server, Reliable) void Server_ReturnToLobby();
	UFUNCTION(Server, Reliable) void Server_SendInput(float Throttle, float Steer, bool Jump, bool Boost, bool Drift, float AirRoll, float Pitch, float Yaw, float Roll);
	UFUNCTION(Server, Reliable) void Server_Ping(double SentTime);
	UFUNCTION(Client, Reliable) void Client_Pong(double SentTime);
	UFUNCTION(Client, Reliable) void Client_PlayFX(int32 Kind, float Strength, FVector Pos);
	UFUNCTION(Client, Reliable) void Client_ShowMessage(const FString& Text);
	UFUNCTION(Client, Reliable) void Client_JoinRejected(const FString& Reason);
	UFUNCTION(Client, Reliable) void Client_ShowResults();
};
