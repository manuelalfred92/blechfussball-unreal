#pragma once
#include "CoreMinimal.h"
#include "BFSim.h"

// P5b - Physik-Adapter-Schnittstelle.
// Alle Zustände in BF-Koordinaten (UU): X = Länge, Tore bei +-5120 (P13: Originalmass);
// Y = Breite; Z = Höhe (1 UU = 1 cm). Teams: 0 = Blau, 1 = Orange.
// Diese Headerdatei bindet nur UE-Typen ein (keine RocketSim-Header).
// Die Legacy-Physik (FBFSim) bleibt unverändert; P10a macht RocketSim zum
// Standard und Legacy nur mit explizitem -physics=legacy wählbar.

enum class EBFPhysBackend : uint8
{
	Legacy = 0,
	RocketSim = 1
};

// Globale, zentral abgelegte Wahl aus -physics=... (Standard: RocketSim).
// Wird zentral in ABFGameMode::BeginPlay (token-genau) gesetzt und geloggt.
// Zugriff nur über die Getter/Setter in BFPhysics.cpp.
extern BLECHFUSSBALL_API EBFPhysBackend G_BFPhysicsBackend;
BLECHFUSSBALL_API EBFPhysBackend GetBFPhysicsBackend();
BLECHFUSSBALL_API void SetBFPhysicsBackend(EBFPhysBackend Backend);

// P9-Testknopf Ballmasse: globale Skalierung der RocketSim-Ballmasse
// (ballMass = RLConst::BALL_MASS_BT * Scale). Standard
// BFConfig::BallMassScale = 1.0 (RL-Referenz, Ballmasse 30).
// Wird zentral in ABFGameMode::BeginPlay aus -bf.BallMassScale=<zahl>
// gesetzt (geklemmt 0.5..3.0, ungültig -> BFConfig::BallMassScale) und
// von FBFPhysicsRocketSim::Init an BFRS::SetBallMassScale weitergereicht.
extern BLECHFUSSBALL_API float G_BFBallMassScale;
BLECHFUSSBALL_API float GetBFBallMassScale();
BLECHFUSSBALL_API void SetBFBallMassScale(float Scale);

// Klemmt auf 0.5..3.0; NaN -> BFConfig::BallMassScale (Standard).
inline float BFClampBallMassScale(float Scale)
{
	return FMath::IsNaN(Scale) ? BFConfig::BallMassScale : FMath::Clamp(Scale, 0.5f, 3.0f);
}

// Sucht das Token "bf.BallMassScale=<zahl>" in der Kommandozeile und
// gibt den geklemmten Wert aus (Fehlt/ungültig -> BFConfig::BallMassScale). Token-genau
// wie bei physics=, aber der URL-Parser zerlegt "-bf.BallMassScale=1.5"
// in "-bf" + ".BallMassScale=1.5" - deshalb zählen auch ein führendes
// "." (URL-Fragment) und das nackte "BallMassScale=" als Präfix.
inline float BFParseBallMassScaleFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("BallMassScale="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("BallMassScale=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+') || Rest[0] == TEXT('.')))
		{
			continue;
		}
		return BFClampBallMassScale(FCString::Atod(*Rest));
	}
	return BFConfig::BallMassScale;
}

// P9-Testknopf Lenkung: globale Skalierung des Steer-Eingabewerts in
// FBFPhysicsRocketSim::SetCarInput (Steer * Scale, danach auf -1..1
// geklemmt; Throttle/Yaw/Roll/Pitch unveraendert, Legacy unveraendert).
// Standard BFConfig::SteerScale = 1.0 (RL-Referenz). Wird zentral in
// ABFGameMode::BeginPlay aus -bf.SteerScale=<zahl> gesetzt (geklemmt
// 0.5..2.0, ungültig -> BFConfig::SteerScale).
extern BLECHFUSSBALL_API float G_BFSteerScale;
BLECHFUSSBALL_API float GetBFSteerScale();
BLECHFUSSBALL_API void SetBFSteerScale(float Scale);

// Klemmt auf 0.5..2.0; NaN -> BFConfig::SteerScale (Standard).
inline float BFClampSteerScale(float Scale)
{
	return FMath::IsNaN(Scale) ? BFConfig::SteerScale : FMath::Clamp(Scale, 0.5f, 2.0f);
}

// Sucht das Token "bf.SteerScale=<zahl>" in der Kommandozeile und
// gibt den geklemmten Wert aus (Fehlt/ungültig -> BFConfig::SteerScale).
// Analog zu BFParseBallMassScaleFromCommandLine: das URL-Parser zerlegt
// "-bf.SteerScale=1.2" in "-bf" + ".SteerScale=1.2" - deshalb zählen auch
// ein führendes "." (URL-Fragment) und das nackte "SteerScale=" als Präfix.
inline float BFParseSteerScaleFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("SteerScale="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("SteerScale=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+') || Rest[0] == TEXT('.')))
		{
			continue;
		}
		return BFClampSteerScale(FCString::Atod(*Rest));
	}
	return BFConfig::SteerScale;
}

// P11-5-Testknopf Schwerkraft: globale Skalierung von
// MutatorConfig.gravity (RLConst::GRAVITY_Z * Scale, geklemmt
// 0.8..1.5). Standard BFConfig::GravityScale = 1.0 (RL-Referenz).
// Wird zentral in ABFGameMode::BeginPlay aus -bf.GravityScale=<zahl>
// gesetzt (geklemmt 0.8..1.5, ungültig -> BFConfig::GravityScale) und
// von FBFPhysicsRocketSim::Init an BFRS::SetGravityScale weitergereicht.
// Wirkt auf Auto und Ball, nicht auf Beschleunigung/Bremsen/Boost/carMass.
extern BLECHFUSSBALL_API float G_BFGravityScale;
BLECHFUSSBALL_API float GetBFGravityScale();
BLECHFUSSBALL_API void SetBFGravityScale(float Scale);

// Klemmt auf 0.8..1.5; NaN -> BFConfig::GravityScale (Standard).
inline float BFClampGravityScale(float Scale)
{
	return FMath::IsNaN(Scale) ? BFConfig::GravityScale : FMath::Clamp(Scale, 0.8f, 1.5f);
}

// Sucht das Token "bf.GravityScale=<zahl>" in der Kommandozeile und
// gibt den geklemmten Wert aus (Fehlt/ungültig -> BFConfig::GravityScale).
// Analog zu BFParseSteerScaleFromCommandLine: der URL-Parser zerlegt
// "-bf.GravityScale=1.15" in "-bf" + ".GravityScale=1.15" - deshalb
// zählen auch ein führendes "." (URL-Fragment) und das nackte
// "GravityScale=" als Präfix.
inline float BFParseGravityScaleFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("GravityScale="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("GravityScale=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+') || Rest[0] == TEXT('.')))
		{
			continue;
		}
		return BFClampGravityScale(FCString::Atod(*Rest));
	}
	return BFConfig::GravityScale;
}

// P11-7-Testknopf Balltreffer: globale Skalierung von
// MutatorConfig.ballHitExtraForceScale (geklemmt 0.3..1.5). Standard
// BFConfig::BallHitScale = 1.0 (RL-Referenz). Wird zentral in
// ABFGameMode::BeginPlay aus -bf.BallHitScale=<zahl> gesetzt und
// von FBFPhysicsRocketSim::Init an BFRS::SetBallHitScale weitergereicht.
extern BLECHFUSSBALL_API float G_BFBallHitScale;
BLECHFUSSBALL_API float GetBFBallHitScale();
BLECHFUSSBALL_API void SetBFBallHitScale(float Scale);

// Klemmt auf 0.3..1.5; NaN -> BFConfig::BallHitScale (Standard).
inline float BFClampBallHitScale(float Scale)
{
	return FMath::IsNaN(Scale) ? BFConfig::BallHitScale : FMath::Clamp(Scale, 0.3f, 1.5f);
}

// Sucht das Token "bf.BallHitScale=<zahl>" (analog zu
// BFParseGravityScaleFromCommandLine: URL-Fragment "." und nackter
// Name zaehlen als Praefix).
inline float BFParseBallHitScaleFromCommandLine(const FString& CommandLine)
{
	TArray<FString> Tokens;
	CommandLine.ParseIntoArrayWS(Tokens, nullptr, true);
	for (const FString& Token : Tokens)
	{
		FString T = Token;
		while (T.StartsWith(TEXT("-"))) T = T.Mid(1);
		const int32 Pos = T.Find(TEXT("BallHitScale="), ESearchCase::IgnoreCase);
		if (Pos < 0) continue;
		const FString Prefix = T.Left(Pos);
		if (!Prefix.IsEmpty() && !Prefix.Equals(TEXT("bf."), ESearchCase::IgnoreCase) && !Prefix.Equals(TEXT(".")))
		{
			continue;
		}
		const FString Rest = T.Mid(Pos + FString(TEXT("BallHitScale=")).Len());
		if (Rest.IsEmpty() || !(FChar::IsDigit(Rest[0]) || Rest[0] == TEXT('-') || Rest[0] == TEXT('+') || Rest[0] == TEXT('.')))
		{
			continue;
		}
		return BFClampBallHitScale(FCString::Atod(*Rest));
	}
	return BFConfig::BallHitScale;
}

// Parser (in Tests prüfbar, Implementierung in BFPhysics.cpp):
// "rocketsim" (Groß-/Kleinschreibung egal) -> RocketSim; "legacy"
// (ebenfalls case-insensitiv) -> Legacy; jeder andere Wert (inkl. leer)
// -> RocketSim (Standard, P10a).
BLECHFUSSBALL_API EBFPhysBackend BFPhysicsBackendFromValue(const FString& Value);

// Sucht das Token "physics=<wert>" (mit einem oder zwei führenden '-',
// z. B. "-physics=rocketsim") in der Kommandozeile und gibt den Wert
// über BFPhysicsBackendFromValue aus. Token-genau: "-xphysics=..." oder
// "physics=..." in einem anderen Wort zählen nicht. Fehlt der Schalter,
// gilt RocketSim (Standard); ein unbekannter Wert fällt ebenfalls auf
// RocketSim zurück und wird mit UE_LOG-Warning (mit dem Wert) gemeldet.
BLECHFUSSBALL_API EBFPhysBackend BFPhysicsBackendFromCommandLine(const FString& CommandLine);

struct FBFPhysCarState
{
	int32 Slot = -1; // Slot (0..n-1), durch AddCar/GetCarState gesetzt
	int32 Team = -1; // 0 = Blau, 1 = Orange
	FVector Pos = FVector::ZeroVector; // BF-Koordinaten, UU
	FQuat Rot = FQuat::Identity;       // BF-Achsen: lokale X = Vorne, Y = Rechts, Z = Hoch
	FVector Vel = FVector::ZeroVector; // BF-Koordinaten, UU/s
	FVector AngVel = FVector::ZeroVector; // BF-Koordinaten, rad/s
	float Boost = 33.f;                // 0..100
	bool bGrounded = true;
	bool bSupersonic = false;
	bool bBoosting = false;
	bool bHasJumped = false;  // aus RocketSim CarState (P7)
	bool bHasFlipped = false; // aus RocketSim CarState (P7)
	bool bIsDemoed = false;   // aus RocketSim CarState (P7)
};

struct FBFPhysBallState
{
	FVector Pos = FVector::ZeroVector; // BF-Koordinaten, UU
	FQuat Rot = FQuat::Identity;       // BF-Achsen
	FVector Vel = FVector::ZeroVector; // BF-Koordinaten, UU/s
	FVector AngVel = FVector::ZeroVector; // BF-Koordinaten, rad/s
};

struct FBFPhysPadState
{
	FVector Pos = FVector::ZeroVector; // BF-Koordinaten, UU
	bool bBig = false;
	bool bActive = true;
	float Cooldown = 0.f; // Sekunden Rest-Cooldown (0 = abgeholt/aktiv)
};

enum class EBFPhysEventType : uint8
{
	Goal = 0,
	Bump = 1,
	Demolition = 2,
	PadPickup = 3,
	// Auto-Ball-Kontakt (P7a): Erkennung ueber RocketSim
	// CarState.ballHitInfo (tickCountWhenHit / isValid) - nur ein Auto,
	// das den Ball tatsaechlich beruehrt hat, meldet. Demoed-Autos
	// melden nie. Pro Kontakt-Episode wird der Peak von
	// |Delta Ballgeschwindigkeit| ueber alle Schritte gespeichert und
	// genau einmal gemeldet, sobald Peak > 100 uu/s.
	// Slot = treffendes Auto, Strength = Peak-|Delta Ballgeschwindigkeit|,
	// Pos = Ballposition beim Peak-Schritt.
	BallHit = 4
};

struct FBFPhysEvent
{
	EBFPhysEventType Type = EBFPhysEventType::Goal;
	int32 Slot = -1;      // Hauptauto (Schütze/Treffer/Pad): Slot, -1 wenn unbekannt
	int32 OtherSlot = -1; // Gegenauto (Bump/Demolition): Slot
	int32 Team = -1;      // Tor: erzielendes Team; sonst Team von Slot
	int32 PadIndex = -1;  // PadPickup: Index in GetPads()
	float Strength = 0.f; // Bump/Demolition: Stärke (falls bekannt, sonst 0)
	FVector Pos = FVector::ZeroVector; // BF-Koordinaten, falls bekannt
};

// Abstrakte Physik-Backend-Schnittstelle für P6. Nur was P6 braucht:
// Arena/Autos anlegen/entfernen, Eingaben setzen, festen Schritt, Zustände
// lesen/setzen, Pads, Ereignisse abholen. Implementierung in P5b:
// FBFPhysicsRocketSim (120 Hz). Legacy bleibt FBFSim (kein Adapter nötig).
class IBFPhysics
{
public:
	virtual ~IBFPhysics() = default;

	// Erzeugt die Arena. Gibt false mit OutError zurück statt abzustürzen
	// (z. B. fehlendes Mesh). Nur einmal pro Prozess erfolgreich initialisierbar.
	virtual bool Init(FString& OutError) = 0;
	virtual bool IsInitialized() const = 0;

	// Legt ein Octane-Auto für (Team, Slot) an. Slot muss eindeutig sein.
	// Gibt false zurück, wenn nicht initialisiert oder Slot schon belegt ist.
	// HitboxClass: Index in BFConfig::HitboxClasses (0 = Octane).
	virtual bool AddCar(int32 Team, int32 Slot, int32 HitboxClass = 0) = 0;
	virtual bool RemoveCar(int32 Slot) = 0;
	// Entfernt alle vorhandenen Autos (Formatwechsel: alte Autos duerfen
	// nicht ueberleben). Gibt die Anzahl entfernter Autos zurueck.
	virtual int32 RemoveAllCars() = 0;
	// Aktuelle Anzahl der Autos im Adapter (fuer Tests / Formatwechsel).
	virtual int32 CarCount() const = 0;

	// Setzt alle Autos (jeweils per Slot aus CarState.Slot) und den Ball
	// auf die übergebenen Zustände (z. B. Anstoß). Zustände ohne Slot >= 0
	// werden übersprungen.
	virtual void ResetKickoff(const TArray<FBFPhysCarState>& Cars, const FBFPhysBallState& Ball) = 0;

	virtual void SetCarInput(int32 Slot, const FBFInput& Input) = 0;

	// Fester 120-Hz-Schritt mit Restübertrag: Dt wird in 1/120-s-Schritte
	// zerlegt, der Rest trägt in den nächsten Aufruf. Maximal 8 Schritte
	// pro Aufruf (Nachhol-Obergrenze, darüber wird der Rest verworfen),
	// keine Schritte bei Dt <= 0. Zustände werden nach jedem Schritt
	// neu abgeholt.
	virtual void Step(float Dt) = 0;

	virtual bool GetCarState(int32 Slot, FBFPhysCarState& Out) = 0;
	virtual bool SetCarState(int32 Slot, const FBFPhysCarState& State) = 0;
	virtual bool GetBallState(FBFPhysBallState& Out) = 0;
	virtual bool SetBallState(const FBFPhysBallState& State) = 0;

	virtual bool GetPads(TArray<FBFPhysPadState>& Out) = 0;

	// Ereignisse seit dem letzten Aufruf (Tor, Bump, Demolition, Pad).
	// Leert die Warteschlange.
	virtual TArray<FBFPhysEvent> ConsumeEvents() = 0;

	// Issue #2: Zerstörung (Demolition) umschalten; false = Kontakte stossen
	// nur an. Standard an. Gibt false zurueck, wenn nicht initialisiert.
	virtual bool SetDemolitionEnabled(bool bEnabled) = 0;
};
