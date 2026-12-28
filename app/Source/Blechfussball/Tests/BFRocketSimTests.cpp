// P5a - RocketSim-Modul und Mesh-Export: BFArenaGeometry::ExportRocketSimMesh
// und die schmale BFRS-Schnittstelle. Zustände sind in RS-Koordinaten (UU),
// Z identisch zu BF. Init ist einmalig pro Prozess: alle Tests exportieren
// zuerst das Mesh und rufen Init auf (zweiter Aufruf mit gültigem Ordner
// gibt true zurück); MissingMesh prüft die Vorab-Validierung unabhängig.
#include "../BFArenaGeometry.h"
#include "BFRocketSim.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManagerGeneric.h"

namespace
{
	FString MeshRoot()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
	}

	bool EnsureRocketSim(FString& OutError)
	{
		FString ExportError;
		if (!BFArenaGeometry::ExportRocketSimMesh(MeshRoot(), ExportError))
		{
			OutError = ExportError;
			return false;
		}
		return BFRS::Init(MeshRoot(), OutError);
	}

	int32 MakeArena(FString& OutError)
	{
		if (!EnsureRocketSim(OutError)) return -1;
		// Roh-Tests pruefen RL-Referenzwerte: BFRS::GBallMassScale ist
		// global und wird vom Adapter (FBFPhysicsRocketSim::Init) auf
		// BFConfig::BallMassScale gesetzt (seit P9-Testwert 1.5). Hier
		// explizit auf 1.0 zuruecksetzen, sonst sinkt z. B. der Ball
		// bei InitAndRest massabhaengig ein (91.25 statt 93.15).
		BFRS::SetBallMassScale(1.0f);
		BFRS::SetGravityScale(1.0f); // P11-5: RL-Referenz-Schwerkraft
		BFRS::SetBallHitScale(1.0f); // P11-7: RL-Referenz
		BFRS::SetHitboxMode(0); // P11-3: RL-Referenz = Octane (Standard ist jetzt 1)
		FString ArenaError;
		const int32 Handle = BFRS::CreateArena(120.f, &ArenaError);
		if (Handle < 0) OutError = ArenaError;
		return Handle;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimMeshExport, TEXT("Blechfussball.RocketSim.MeshExport"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimMeshExport::RunTest(const FString& Parameters)
{
	FString Err;
	TestTrue(TEXT("Export schlägt nicht fehl"), BFArenaGeometry::ExportRocketSimMesh(MeshRoot(), Err));
	if (!Err.IsEmpty()) AddInfo(TEXT("Export-Fehler: ") + Err);
	const FString File = FPaths::Combine(MeshRoot(), TEXT("soccar"), TEXT("bf_arena_soccar_s115_h115.cmf"));
	TestTrue(TEXT(".cmf-Datei existiert"), FPaths::FileExists(File));
	FArchive* Reader = IFileManager::Get().CreateFileReader(*File);
	TestNotNull(TEXT(".cmf lesbar"), Reader);
	if (Reader)
	{
		int32 NumTris = 0, NumVerts = 0;
		Reader->Serialize(&NumTris, sizeof(int32));
		Reader->Serialize(&NumVerts, sizeof(int32));
		delete Reader;
		AddInfo(FString::Printf(TEXT("Dreiecke=%d Punkte=%d"), NumTris, NumVerts));
		TestTrue(TEXT("Dreiecke > 0"), NumTris > 0);
		TestTrue(TEXT("Punkte > 0"), NumVerts > 0);
		// P9-Feedback 10: exakte Export-Zahl fuer runde Ecken (N=12 je Ecke,
		// 52 Kanten, Rampen inkl. Eck-Patches). Deterministisch aus
		// BFArenaGeometry::Build(); Aenderung hier = Geometrie-Aenderung.
		// P12j: Tor-Rampen-Anfasung an der Stirnwand (GoalRampTaper 384,
		// 6 Stationen) erhoeht die deterministische Zahl (vorher 3592/1912).
		// G3: Torraum-Kollision als abgerundeter Tunnel (2 x 538 statt 2 x 14
		// Dreiecke -> +1048) ergibt 5484/2922.
		TestTrue(TEXT("Export-Dreiecke = 5484 (runde Ecken + Tor-Anfasung P12j + Tor-Tunnel G3)"), NumTris == 5484);
		TestTrue(TEXT("Export-Punkte = 2922 (runde Ecken + Tor-Anfasung P12j + Tor-Tunnel G3)"), NumVerts == 2922);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimInitAndRest, TEXT("Blechfussball.RocketSim.InitAndRest"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimInitAndRest::RunTest(const FString& Parameters)
{
	FString Err;
	const int32 Arena = MakeArena(Err);
	TestTrue(TEXT("Arena erstellt") + (Err.IsEmpty() ? FString() : TEXT(": ") + Err), Arena >= 0);
	if (Arena < 0) return false;
	const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
	TestTrue(TEXT("Octane angelegt"), Car >= 0);
	if (Car < 0) { BFRS::DestroyArena(Arena); return false; }
	BFRS::Step(Arena, 240); // 2 s bei 120 Hz
	BFRS::FBFRSBall Ball;
	TestTrue(TEXT("Ball-Zustand lesbar"), BFRS::GetBallState(Arena, Ball));
	AddInfo(FString::Printf(TEXT("Ball z=%.3f"), Ball.Position.Z));
	TestTrue(TEXT("Ball ruht bei 93,15 +- 0,5"), FMath::Abs(Ball.Position.Z - 93.15f) <= 0.5f);
	BFRS::FBFRSMappedCar CarState;
	TestTrue(TEXT("Auto-Zustand lesbar"), BFRS::GetCarState(Arena, Car, CarState));
	AddInfo(FString::Printf(TEXT("Octane z=%.3f"), CarState.Position.Z));
	TestTrue(TEXT("Octane ruht bei 17,03 +- 0,5"), FMath::Abs(CarState.Position.Z - 17.03f) <= 0.5f);
	BFRS::DestroyArena(Arena);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimJump, TEXT("Blechfussball.RocketSim.Jump"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimJump::RunTest(const FString& Parameters)
{
	FString Err;
	const int32 Arena = MakeArena(Err);
	TestTrue(TEXT("Arena erstellt"), Arena >= 0);
	if (Arena < 0) return false;
	const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
	TestTrue(TEXT("Octane angelegt"), Car >= 0);
	if (Car < 0) { BFRS::DestroyArena(Arena); return false; }
	BFRS::SetCarState(Arena, Car, FVector(0.f, -2000.f, 17.f), FQuat::Identity);
	BFRS::Step(Arena, 60); // zur Ruhe kommen
	BFRS::FBFRSMappedCar Rest;
	BFRS::GetCarState(Arena, Car, Rest);
	float MaxZ = Rest.Position.Z;
	BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, true, false, false);
	BFRS::Step(Arena, 1); // Sprung: 1 Tick
	BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 0.f, false, false, false);
	for (int32 i = 0; i < 240; ++i)
	{
		BFRS::Step(Arena, 1);
		BFRS::FBFRSMappedCar S;
		if (BFRS::GetCarState(Arena, Car, S)) MaxZ = FMath::Max(MaxZ, S.Position.Z);
	}
	AddInfo(FString::Printf(TEXT("Sprung: Ruhe z=%.3f max z=%.3f"), Rest.Position.Z, MaxZ));
	TestTrue(TEXT("Sprung erhöht die Höhe deutlich"), MaxZ > Rest.Position.Z + 20.f);
	BFRS::DestroyArena(Arena);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimAirRoll, TEXT("Blechfussball.RocketSim.AirRoll"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimAirRoll::RunTest(const FString& Parameters)
{
	FString Err;
	const int32 Arena = MakeArena(Err);
	TestTrue(TEXT("Arena erstellt"), Arena >= 0);
	if (Arena < 0) return false;
	const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
	TestTrue(TEXT("Octane angelegt"), Car >= 0);
	if (Car < 0) { BFRS::DestroyArena(Arena); return false; }
	// In der Luft starten, Roll-Input (roll=1) 0,5 s halten.
	BFRS::SetCarState(Arena, Car, FVector(0.f, -2000.f, 400.f), FQuat::Identity);
	BFRS::FBFRSMappedCar Before;
	BFRS::GetCarState(Arena, Car, Before);
	BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 0.f, 0.f, 1.f, false, false, false);
	BFRS::Step(Arena, 60); // 0,5 s bei 120 Hz
	BFRS::FBFRSMappedCar After;
	TestTrue(TEXT("Zustand nach Roll-Input lesbar"), BFRS::GetCarState(Arena, Car, After));
	const float Dot = FMath::Abs(Before.Rotation | After.Rotation);
	const float AngleDeg = FMath::RadiansToDegrees(2.f * FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f)));
	AddInfo(FString::Printf(TEXT("Roll: Winkeländerung=%.2f Grad, |angVel|=%.3f"), AngleDeg, After.AngularVelocity.Size()));
	TestTrue(TEXT("Roll-Input dreht die Orientierung (> 20 Grad)"), AngleDeg > 20.f);
	BFRS::DestroyArena(Arena);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimMeshCollision, TEXT("Blechfussball.RocketSim.MeshCollision"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimMeshCollision::RunTest(const FString& Parameters)
{
	// Mesh-Kollision (P5a-Auflage): Ball in RS-Koordinaten (RS.y = BF.X,
	// Endwand bei RS.y = 5888, Tor-Rueckwand bei RS.y = 6900, Ballradius
	// 93,15; P11-6). vel.y = 3000, keine Eingaben.
	FString Err;
	const int32 Arena = MakeArena(Err);
	TestTrue(TEXT("Arena erstellt"), Arena >= 0);
	if (Arena < 0) return false;

	// 1) RS x = 2000 (BF Y = -2000): ausserhalb der Toroeffnung
	//    (Torbreite |RS.x| <= 1026,66825) -> Endwand bei y = 5888.
	//    Ballzentrum: 5888 - Ballradius 93,15 = 5794,85 (+- 30).
	BFRS::SetBallState(Arena, FVector(2000.f, 0.f, 93.15f), FQuat::Identity, FVector(0.f, 3000.f, 0.f));
	float MaxY = -FLT_MAX;
	bool bReversed = false;
	// Bis 6 s laufen (Ball verzögert sich), abbrechen bei Umkehrung.
	// Rückstoß kann langsam sein: jede negative y-Geschwindigkeit oder
	// ein Positionsrückgang > 30 uu ab dem Maximum gilt als Umkehrung.
	for (int32 i = 0; i < 720; ++i)
	{
		BFRS::Step(Arena, 1);
		BFRS::FBFRSBall Ball;
		if (BFRS::GetBallState(Arena, Ball))
		{
			MaxY = FMath::Max(MaxY, Ball.Position.Y);
			if (Ball.Velocity.Y < 0.f || Ball.Position.Y < MaxY - 30.f) { bReversed = true; break; }
		}
	}
	AddInfo(FString::Printf(TEXT("Endwand: max y=%.2f, umkehrt=%s"), MaxY, bReversed ? TEXT("ja") : TEXT("nein")));
	TestTrue(TEXT("Endwand: max y < 5824.85 (5794.85 + 30, nicht durch die Wand)"), MaxY < 5824.85f);
	TestTrue(TEXT("Endwand: max y > 5764.85 (5794.85 - 30, Wand wurde erreicht)"), MaxY > 5764.85f);
	TestTrue(TEXT("Endwand: Ball kehrt um (vel.y < 0)"), bReversed);

	// 2) RS x = 0: durch die Toroeffnung bis zur Tor-Rueckwand
	//    (RS.y = 6900 - Ballradius = 6806,85 erwartet, Toleranz +-30).
	BFRS::SetBallState(Arena, FVector(0.f, 0.f, 93.15f), FQuat::Identity, FVector(0.f, 3000.f, 0.f));
	MaxY = -FLT_MAX;
	bReversed = false;
	// Bis 6 s laufen (Ball verzögert sich), abbrechen bei Umkehrung.
	for (int32 i = 0; i < 720; ++i)
	{
		BFRS::Step(Arena, 1);
		BFRS::FBFRSBall Ball;
		if (BFRS::GetBallState(Arena, Ball))
		{
			MaxY = FMath::Max(MaxY, Ball.Position.Y);
			if (Ball.Velocity.Y < -100.f) { bReversed = true; break; }
		}
	}
	AddInfo(FString::Printf(TEXT("Tor: max y=%.2f, umkehrt=%s"), MaxY, bReversed ? TEXT("ja") : TEXT("nein")));
	TestTrue(TEXT("Tor: max y > 6776.85 (6806.85 - 30, durch die Oeffnung)"), MaxY > 6776.85f);
	TestTrue(TEXT("Tor: max y < 6836.85 (6806.85 + 30, Tor-Rueckwand)"), MaxY < 6836.85f);
	TestTrue(TEXT("Tor: Ball kehrt um (vel.y < 0)"), bReversed);

	// 3) P11-7 Decke: 2355,2 uu (2048 * 1,15). Ball von z=2000 mit
	//    vel.z = 3000 -> Ballzentrum max. 2355,2 - 93,15 = 2262,05 (+- 30),
	//    keine Durchdringung.
	BFRS::SetBallState(Arena, FVector(0.f, 0.f, 2000.f), FQuat::Identity, FVector(0.f, 0.f, 3000.f));
	float MaxZ = -FLT_MAX;
	bool bCeilingReversed = false;
	for (int32 i = 0; i < 360; ++i)
	{
		BFRS::Step(Arena, 1);
		BFRS::FBFRSBall Ball;
		if (BFRS::GetBallState(Arena, Ball))
		{
			MaxZ = FMath::Max(MaxZ, Ball.Position.Z);
			if (Ball.Velocity.Z < 0.f && MaxZ > 2200.f) { bCeilingReversed = true; break; }
		}
	}
	AddInfo(FString::Printf(TEXT("Decke: max z=%.2f (Soll 2262.05 +- 30), umkehrt=%s"), MaxZ, bCeilingReversed ? TEXT("ja") : TEXT("nein")));
	TestTrue(TEXT("Decke: max z < 2292.05 (2262.05 + 30, nicht durch die Decke)"), MaxZ < 2292.05f);
	TestTrue(TEXT("Decke: max z > 2232.05 (2262.05 - 30, Decke wurde erreicht)"), MaxZ > 2232.05f);
	TestTrue(TEXT("Decke: Ball faellt zurueck (vel.z < 0)"), bCeilingReversed);
	BFRS::DestroyArena(Arena);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimMissingMesh, TEXT("Blechfussball.RocketSim.MissingMesh"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimMissingMesh::RunTest(const FString& Parameters)
{
	// Vorab-Validierung ohne RocketSim::Init: Reihenfolge-unabhängig, auch
	// wenn ein anderer Test schon initialisiert hat. Ungültiger Ordner
	// muss false mit Meldung liefern und darf nicht abstürzen.
	FString Err;
	TestTrue(TEXT("ValidateMeshRoot: fehlender Ordner -> false"),
		!BFRS::ValidateMeshRoot(TEXT("C:/__bf_nonexistent__/meshes"), Err));
	TestTrue(TEXT("Fehler enthält Meldung"), !Err.IsEmpty());
	TestTrue(TEXT("Init: fehlender Ordner -> false"),
		!BFRS::Init(TEXT("C:/__bf_nonexistent__/meshes"), Err));
	TestTrue(TEXT("Init-Fehler enthält Meldung"), !Err.IsEmpty());
	TestTrue(TEXT("ValidateMeshRoot: leeres Root -> false"),
		!BFRS::ValidateMeshRoot(FString(), Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimRawPitchSign, TEXT("Blechfussball.RocketSim.RawPitchSign"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimRawPitchSign::RunTest(const FString& Parameters)
{
	// Rohes RocketSim-Vorzeichen (ohne Adapter-Spiegelung): pitch=+1 nickt
	// nach oben, d. h. Forward.Z wird positiv. Der Adapter spiegelt daher.
	FString Err;
	const int32 Arena = MakeArena(Err);
	TestTrue(TEXT("Arena erstellt"), Arena >= 0);
	if (Arena < 0) return false;
	const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
	TestTrue(TEXT("Octane angelegt"), Car >= 0);
	if (Car < 0) { BFRS::DestroyArena(Arena); return false; }
	BFRS::SetCarState(Arena, Car, FVector(0.f, -2000.f, 400.f), FQuat::Identity);
	BFRS::SetCarInput(Arena, Car, 0.f, 0.f, 1.f, 0.f, 0.f, false, false, false);
	BFRS::Step(Arena, 36); // 0,3 s bei 120 Hz
	BFRS::FBFRSMappedCar After;
	TestTrue(TEXT("Zustand lesbar"), BFRS::GetCarState(Arena, Car, After));
	const float FwdZ = After.Rotation.RotateVector(FVector(1.f, 0.f, 0.f)).Z;
	AddInfo(FString::Printf(TEXT("BFRS pitch=+1 0.3s: Forward.Z=%.3f"), FwdZ));
	TestTrue(TEXT("Rohes pitch=+1: Forward.Z positiv (nach oben)"), FwdZ > 0.05f);
	BFRS::DestroyArena(Arena);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRocketSimSideWallExtent, TEXT("Blechfussball.RocketSim.SideWallExtent"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRocketSimSideWallExtent::RunTest(const FString& Parameters)
{
	// P11-6-Nachtrag: RocketSim legt fuer Soccar feste Seitenwand-Ebenen bei
	// |RS.x| = RLConst::ARENA_EXTENT_X an (RS.x = -BF.Y). Nach der Arena-
	// Vergroesserung (Breite 2 * 4710,4) muss die Ebene bei 4710,4 liegen;
	// vorher (4096) stand dort eine unsichtbare Wand im Feld und das Auto
	// kam nicht an die sichtbare Wand/Rampe heran.
	FString Err;
	const int32 Arena = MakeArena(Err);
	TestTrue(TEXT("Arena erstellt"), Arena >= 0);
	if (Arena < 0) return false;

	// 1) Ball ruht im neuen Randstreifen auf ebenem Boden: BF.Y = +4400 -> RS.x = -4400
	//    (Rampenfuss bei 4710,4 - 256 = 4454,4; alte 4096-Ebene wuerde ihn auf ~-4005 druecken).
	BFRS::SetBallState(Arena, FVector(-4400.f, 0.f, 93.15f), FQuat::Identity, FVector::ZeroVector);
	BFRS::Step(Arena, 240);
	BFRS::FBFRSBall Ball;
	TestTrue(TEXT("Ball-Zustand lesbar"), BFRS::GetBallState(Arena, Ball));
	AddInfo(FString::Printf(TEXT("SideWall Ball: nach 2 s RS.x=%.2f (Soll -4400, alte Wand -4005)"), Ball.Position.X));
	TestTrue(FString::Printf(TEXT("Ball nicht von alter 4096-Ebene verschoben (RS.x=%.2f)"), Ball.Position.X),
		FMath::Abs(Ball.Position.X - (-4400.f)) < 30.f);

	// 2) Auto ruht im neuen Randstreifen auf ebenem Boden, abseits des Balls:
	//    RS (-4400, 300, 17.03) = BF (X=300, Y=4400). Identity: Laengsachse entlang
	//    RS.x (Laenge 120,5) -> bei BF.Y=4400 bleibt es vor dem Rampenfuss 4454,4.
	//    Alte 4096-Ebene wuerde es auf ~-4053 druecken.
	const int32 Car = BFRS::AddOctaneCar(Arena, 0, 0);
	TestTrue(TEXT("Octane angelegt"), Car >= 0);
	if (Car >= 0)
	{
		TestTrue(TEXT("Auto gesetzt"), BFRS::SetCarState(Arena, Car, FVector(-4400.f, 300.f, 17.03f),
			FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector, 0.f));
		BFRS::Step(Arena, 180);
		BFRS::FBFRSMappedCar CarState;
		TestTrue(TEXT("Auto-Zustand lesbar"), BFRS::GetCarState(Arena, Car, CarState));
		AddInfo(FString::Printf(TEXT("SideWall Auto: nach 1,5 s RS.x=%.2f Z=%.2f onGround=%d"), CarState.Position.X, CarState.Position.Z, CarState.IsOnGround ? 1 : 0));
		TestTrue(FString::Printf(TEXT("Auto nicht von alter 4096-Ebene verschoben (RS.x=%.2f)"), CarState.Position.X),
			FMath::Abs(CarState.Position.X - (-4400.f)) < 60.f);
	}
	// 3) Fahrt zur Seitenwand: Auto startet bei RS (-3000, 300) = BF (X=300, Y=3000)
	//    mit Fahrtrichtung -RS.x (BF +Y), Vollgas+Boost; Versatz 300 in RS.y meidet
	//    den ruhenden Ball. Alte 4096-Ebene wuerde bei ~-4022 stoppen; jetzt bis
	//    an die neue Wand/Rampe (~-4636), ohne durch die Wand (4710,4) zu gehen.
	if (Car >= 0)
	{
		const FQuat TowardWall(FVector(0.f, 0.f, 1.f), PI); // +RS.x -> -RS.x
		BFRS::SetCarState(Arena, Car, FVector(-3000.f, 300.f, 17.03f), TowardWall, FVector::ZeroVector, FVector::ZeroVector, 100.f);
		BFRS::SetCarInput(Arena, Car, 1.f, 0.f, 0.f, 0.f, 0.f, false, true, false);
		float MinX = 0.f, MaxZ = 0.f, MaxSpeed = 0.f;
		for (int32 i = 0; i < 360; ++i)
		{
			BFRS::Step(Arena, 1);
			BFRS::FBFRSMappedCar S;
			if (BFRS::GetCarState(Arena, Car, S))
			{
				MinX = FMath::Min(MinX, S.Position.X);
				MaxZ = FMath::Max(MaxZ, S.Position.Z);
				MaxSpeed = FMath::Max(MaxSpeed, S.Velocity.Size());
			}
		}
		AddInfo(FString::Printf(TEXT("SideWall Fahrt: min RS.x=%.1f max Z=%.1f max Tempo=%.0f"), MinX, MaxZ, MaxSpeed));
		TestTrue(FString::Printf(TEXT("Fahrt erreicht die neue Seitenwand (min RS.x=%.1f < -4500, alte Wand waere ~-4022)"), MinX), MinX < -4500.f);
		TestTrue(FString::Printf(TEXT("Fahrt nicht durch die Wand (min RS.x=%.1f > -4710.4)"), MinX), MinX > -4710.4f);
		TestTrue(FString::Printf(TEXT("Fahrt klettert Rampe/Wand hoch (max Z=%.1f > 1500)"), MaxZ), MaxZ > 1500.f);
	}
	BFRS::DestroyArena(Arena);
	return true;
}
