#include "BFRocketSim.h"
#include "Misc/Paths.h"
#include "HAL/FileManagerGeneric.h"

// Einzige Stelle im Projekt, die RocketSim-Header einbindet. Framework.h
// definiert global `typedef uint8_t byte` - deshalb nur hier, nicht in
// oeffentlichen Headern.
// Clang (Linux-Build) warnt in den mitgelieferten Bullet-Headern vor der
// Initialisierungsreihenfolge in btCollisionWorld (MSVC nicht, dort waere es
// in der Third-Party fehl am Platz); -Werror macht daraus einen Fehler.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wreorder-ctor"
#endif
#include "RocketSim.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace
{
	struct FArenaEntry
	{
		RocketSim::Arena* Arena = nullptr;
		TArray<RocketSim::Car*> Cars;
		TArray<BFRS::FBFRSArenaEvent> PendingEvents;
	};

	TMap<int32, FArenaEntry> Arenas;
	int32 NextHandle = 0;
	float GBallMassScale = 1.0f; // P9-Testknopf: ballMass = BALL_MASS_BT * Scale
	float GGravityScale = 1.0f; // P11-5-Testknopf: gravity = GRAVITY_Z * Scale
	float GBallHitScale = 1.0f; // P11-7-Testknopf: ballHitExtraForceScale
	int32 GHitboxMode = 1; // P11-3/P12g: 0 = Octane (rl_nah-Standard seit P12m), 1 = grosse Sichtbox (custom), 2 = formnahe konvexe Huelle (waehlbar)
	// P13: Arena-Skala (Originalmass 1,0, entspricht BFConfig::ArenaHorizontalScale).
	// BFRocketSim darf BFConfig nicht einbinden - Bounds, Custom-Boost-Pads
	// und goalBaseThresholdY werden wie dort mit dieser Skala gebildet.
	constexpr float GArenaScale = 1.0f;

	// P12g/P12h: Formnahe, einfache Hitbox-Huelle (Modus 2) - MUSS mit
	// BFConfig::BFGetShapeHullProfile uebereinstimmen: Seitenprofil (X/Z) in
	// Auto-Lokal-UU mit halber Breite je Punkt; jeder Punkt wird als
	// (X, -HalfY, Z) und (X, +HalfY, Z) in die btConvexHullShape gegeben
	// (Reihenfolge wie BFGetShapeHullVertices: je Punkt links dann rechts).
	// P12h/P12i nach Nutzerzeichnung: flaches waagerechtes Dach auf Z 35,1
	// von Heck bis Dachvorn, gerade Frontschraege, senkrechtes Heck,
	// Unterboden auf Z 1,4 (18,4 ueber Boden, wie Octane-Hitbox-Unterkante;
	// P12i gegen Haengenbleiben an Wandfuss-Rundungen/Ecken und am Tor).
	// Test Blechfussball.Adapter.HitboxMode prueft die Gleichheit.
	struct FShapeHullPoint { float X; float Z; float HalfY; };
	const FShapeHullPoint GShapeHullProfile[] = {
		{ -52.6f,   1.4f, 34.0f }, // Heck unten
		{ -52.6f,  35.1f, 27.0f }, // Heck oben (waagerechtes Dach)
		{  22.0f,  35.1f, 19.0f }, // Dach vorn
		{  80.4f,   5.0f, 33.5f }, // Nase oben (gerade Frontschraege)
		{  80.4f,   1.4f, 34.0f }, // Nase unten
	};
	constexpr int32 GShapeHullProfileCount = UE_ARRAY_COUNT(GShapeHullProfile);
	static_assert(GShapeHullProfileCount * 2 <= RocketSim::CarConfig::MAX_HULL_POINTS, "zu viele Huelle-Punkte fuer CarConfig");

	// P11-7/P12e: Octane-Traegheit manuell setzen (Bullet wuerde sie aus der
	// groesseren/geformten Hitbox berechnen; RL nimmt die Octane-Hitbox).
	void PinOctaneInertia(RocketSim::Car* Car)
	{
		if (!Car) return;
		const float Mass = RocketSim::RLConst::CAR_MASS_BT;
		const RocketSim::Vec Half = RocketSim::CAR_CONFIG_OCTANE.hitboxSize * (1.f / 50.f) * 0.5f;
		const float hx = Half.x, hy = Half.y, hz = Half.z;
		const btVector3 Inertia(Mass / 3.f * (hy * hy + hz * hz),
			Mass / 3.f * (hx * hx + hz * hz),
			Mass / 3.f * (hx * hx + hy * hy));
		Car->_rigidBody.setMassProps(Mass, Inertia);
		Car->_rigidBody.updateInertiaTensor();
	}

	bool bInitialized = false;
	// Merker: RocketSim::Init selbst (nach gueltiger Validierung) ist
	// fehlgeschlagen. Dann darf im selben Prozess kein zweiter Versuch
	// gestartet werden (Mutex kann haengen bleiben). Validierungsfehler
	// setzen diesen Merker NICHT - sie haben RocketSim::Init nie erreicht.
	bool bInitFailed = false;
	// P14: Aktives Arena-Mesh (Originalmass 5120 x 4096, Decke 2048, Ecken
	// 45 Grad mit Uebergangsrundungen, Tormund exakt, Deckenrampe 512).
	// RocketSim::Init laedt ALLE .cmf im soccar-Ordner - alte Caches duerfen
	// daher nicht mit. Init kopiert nur diese Datei in einen Staging-Ordner,
	// leert ihn vorher und initialisiert mit dem.
	const FString ActiveMeshFileName = TEXT("bf_arena_soccar_s100_h100_p14.cmf");

	int32 CarIndexOf(const FArenaEntry& Entry, const RocketSim::Car* Car)
	{
		for (int32 i = 0; i < Entry.Cars.Num(); ++i)
		{
			if (Entry.Cars[i] == Car) return i;
		}
		return -1;
	}

	void OnGoalScore(RocketSim::Arena* /*Arena*/, RocketSim::Team ScoringTeam, void* UserInfo)
	{
		const int32 Handle = static_cast<int32>(reinterpret_cast<uintptr_t>(UserInfo));
		FArenaEntry* Entry = Arenas.Find(Handle);
		if (!Entry) return;
		BFRS::FBFRSArenaEvent Ev;
		Ev.Type = BFRS::EBFRSArenaEventType::Goal;
		Ev.Team = (ScoringTeam == RocketSim::Team::BLUE) ? 0 : 1;
		Entry->PendingEvents.Add(Ev);
	}

	void OnCarBump(RocketSim::Arena* /*Arena*/, RocketSim::Car* Bumper, RocketSim::Car* Victim, bool bIsDemo, void* UserInfo)
	{
		const int32 Handle = static_cast<int32>(reinterpret_cast<uintptr_t>(UserInfo));
		FArenaEntry* Entry = Arenas.Find(Handle);
		if (!Entry || !Bumper || !Victim) return;
		BFRS::FBFRSArenaEvent Ev;
		Ev.Type = bIsDemo ? BFRS::EBFRSArenaEventType::Demolition : BFRS::EBFRSArenaEventType::Bump;
		Ev.CarIndex = CarIndexOf(*Entry, Bumper);
		Ev.OtherCarIndex = CarIndexOf(*Entry, Victim);
		Ev.Team = (Bumper->team == RocketSim::Team::BLUE) ? 0 : 1;
		Entry->PendingEvents.Add(Ev);
	}

	FVector VecToFVector(const RocketSim::Vec& V)
	{
		return FVector(V.x, V.y, V.z);
	}

	RocketSim::Vec FVectorToVec(const FVector& V)
	{
		return RocketSim::Vec(V.X, V.Y, V.Z);
	}

	// RotMat-Spalten sind forward/right/up in RS-Achsen.
	FQuat RotMatToQuat(const RocketSim::RotMat& M)
	{
		const float m00 = M.forward.x, m01 = M.right.x, m02 = M.up.x;
		const float m10 = M.forward.y, m11 = M.right.y, m12 = M.up.y;
		const float m20 = M.forward.z, m21 = M.right.z, m22 = M.up.z;
		const float Trace = m00 + m11 + m22;
		FQuat Q = FQuat::Identity;
		if (Trace > 0.f)
		{
			const float s = FMath::Sqrt(Trace + 1.f) * 2.f;
			Q.X = (m21 - m12) / s;
			Q.Y = (m02 - m20) / s;
			Q.Z = (m10 - m01) / s;
			Q.W = 0.25f * s;
		}
		else if (m00 > m11 && m00 > m22)
		{
			const float s = FMath::Sqrt(1.f + m00 - m11 - m22) * 2.f;
			Q.X = 0.25f * s;
			Q.Y = (m01 + m10) / s;
			Q.Z = (m02 + m20) / s;
			Q.W = (m21 - m12) / s;
		}
		else if (m11 > m22)
		{
			const float s = FMath::Sqrt(1.f + m11 - m00 - m22) * 2.f;
			Q.X = (m01 + m10) / s;
			Q.Y = 0.25f * s;
			Q.Z = (m12 + m21) / s;
			Q.W = (m02 - m20) / s;
		}
		else
		{
			const float s = FMath::Sqrt(1.f + m22 - m00 - m11) * 2.f;
			Q.X = (m02 + m20) / s;
			Q.Y = (m12 + m21) / s;
			Q.Z = 0.25f * s;
			Q.W = (m10 - m01) / s;
		}
		return Q.GetNormalized();
	}

	RocketSim::RotMat QuatToRotMat(const FQuat& Q)
	{
		return RocketSim::RotMat(
			FVectorToVec(Q.RotateVector(FVector(1.f, 0.f, 0.f))),
			FVectorToVec(Q.RotateVector(FVector(0.f, 1.f, 0.f))),
			FVectorToVec(Q.RotateVector(FVector(0.f, 0.f, 1.f))));
	}

	FString ToAbsolutePath(const FString& Path)
	{
		// Absolute Pfade unveraendert; relative (z. B. ProjectSavedDir()
		// mit ".."-Segmenten) gegen das Prozess-BaseDir auflösen.
		return FPaths::IsRelative(Path) ? FPaths::ConvertRelativePathToFull(Path) : Path;
	}

	FArenaEntry* FindArena(int32 Handle)
	{
		FArenaEntry* Entry = Arenas.Find(Handle);
		return (Entry && Entry->Arena) ? Entry : nullptr;
	}

	// Prueft eine .cmf-Datei: Kopf (int32 Dreiecke, int32 Punkte) plausibel
	// (> 0, Obergrenze) und Dateigroesse exakt passend zur Anzahl
	// (8 + Dreiecke*3*int32 + Punkte*3*float). Keine RocketSim-Beteiligung.
	bool ValidateCmfFile(const FString& File, FString& OutError)
	{
		const int64 Size = IFileManager::Get().FileSize(*File);
		if (Size < 8)
		{
			OutError = FString(TEXT("BFRocketSim: .cmf-Datei zu kurz/leer: ")) + File;
			return false;
		}
		FArchive* Reader = IFileManager::Get().CreateFileReader(*File);
		if (!Reader)
		{
			OutError = FString(TEXT("BFRocketSim: .cmf-Datei nicht lesbar: ")) + File;
			return false;
		}
		int32 NumTris = 0, NumVerts = 0;
		Reader->Serialize(&NumTris, sizeof(int32));
		Reader->Serialize(&NumVerts, sizeof(int32));
		delete Reader;
		if (NumTris <= 0 || NumVerts <= 0 || NumTris > 1000000 || NumVerts > 1000000)
		{
			OutError = FString::Printf(TEXT("BFRocketSim: unplausibler cmf-Kopf in %s (Dreiecke=%d, Punkte=%d)."), *File, NumTris, NumVerts);
			return false;
		}
		const int64 Expected = int64(8) + int64(NumTris) * 3 * 4 + int64(NumVerts) * 3 * 4;
		if (Size != Expected)
		{
			OutError = FString::Printf(TEXT("BFRocketSim: cmf-Groesse passt nicht zum Kopf in %s (Ist=%lld, erwartet=%lld)."), *File, Size, Expected);
			return false;
		}
		return true;
	}
}

bool BFRS::ValidateMeshRoot(const FString& CollisionMeshesRoot, FString& OutError)
{
	OutError.Reset();
	if (CollisionMeshesRoot.IsEmpty())
	{
		OutError = TEXT("BFRocketSim: CollisionMeshesRoot ist leer.");
		return false;
	}
	FString Abs = ToAbsolutePath(CollisionMeshesRoot);
	if (!FPaths::DirectoryExists(Abs))
	{
		OutError = FString(TEXT("BFRocketSim: Mesh-Ordner fehlt: ")) + Abs;
		return false;
	}
	const FString SoccarDir = FPaths::Combine(Abs, TEXT("soccar"));
	if (!FPaths::DirectoryExists(SoccarDir))
	{
		OutError = FString(TEXT("BFRocketSim: Ordner soccar fehlt: ")) + SoccarDir;
		return false;
	}
	// Nur die versionierte Datei zaehlt (P14: s100_h100_p14 mit RL-Eckenform):
	// aeltere Caches im selben Ordner duerfen Init nicht vergiften, da
	// RocketSim::Init alle .cmf laedt. Andere Dateien werden ignoriert.
	const FString ActiveFile = FPaths::Combine(SoccarDir, ActiveMeshFileName);
	if (!FPaths::FileExists(ActiveFile))
	{
		OutError = FString(TEXT("BFRocketSim: Aktives Mesh fehlt: ")) + ActiveFile;
		return false;
	}
	if (!ValidateCmfFile(ActiveFile, OutError)) return false;
	return true;
}

bool BFRS::Init(const FString& CollisionMeshesRoot, FString& OutError)
{
	// Validierung zuerst, unabhaengig vom Initialisierungsstatus: so
	// meldet ein ungueltiger Ordner immer false statt zu initialisieren
	// oder abzubrechen (RocketSim::Init / Arena::Create koennen exit()).
	if (!ValidateMeshRoot(CollisionMeshesRoot, OutError))
	{
		return false;
	}
	if (bInitFailed)
	{
		OutError = TEXT("BFRocketSim: Init wurde in diesem Prozess bereits fehlgeschlagen - kein zweiter Versuch.");
		return false;
	}
	if (bInitialized)
	{
		OutError.Reset();
		return true;
	}
	const FString Abs = ToAbsolutePath(CollisionMeshesRoot);
	// Staging: RocketSim::Init laedt alle .cmf im soccar-Ordner - der
	// alte 1,0x-Cache (bf_arena_soccar.cmf) duerfte daher nicht mit in
	// die Kollision gelangen. Nur die versionierte Datei in einen
	// eigenen Staging-Ordner kopieren (Original bleibt unberuehrt).
	const FString StagedDir = FPaths::Combine(Abs, TEXT("active"), TEXT("soccar"));
	IFileManager::Get().MakeDirectory(*StagedDir, true);
	const FString StagedFile = FPaths::Combine(StagedDir, ActiveMeshFileName);
	const FString SourceFile = FPaths::Combine(Abs, TEXT("soccar"), ActiveMeshFileName);
	// P11-7: ALLE alten .cmf im Staging loeschen (RocketSim::Init laedt
	// jede .cmf im Ordner), sonst koennte ein veraltetes Mesh (2048er
	// Decke) neben dem neuen h115-Cache mitgeladen werden.
	{
		TArray<FString> StagedFiles;
		IFileManager::Get().FindFilesRecursive(StagedFiles, *StagedDir, TEXT("*.cmf"), true, false);
		for (const FString& Old : StagedFiles) IPlatformFile::GetPlatformPhysical().DeleteFile(*Old);
	}
	if (!IPlatformFile::GetPlatformPhysical().CopyFile(*StagedFile, *SourceFile))
	{
		OutError = FString(TEXT("BFRocketSim: Staging-Kopie des Meshes fehlgeschlagen: ")) + StagedFile;
		return false;
	}
	const std::filesystem::path Path(TCHAR_TO_UTF8(*FPaths::Combine(Abs, TEXT("active"))));
	try
	{
		RocketSim::Init(Path, true);
	}
	catch (const std::exception& E)
	{
		bInitFailed = true;
		OutError = FString(TEXT("BFRocketSim: RocketSim::Init fehlgeschlagen: ")) + UTF8_TO_TCHAR(E.what());
		return false;
	}
	catch (...)
	{
		bInitFailed = true;
		OutError = TEXT("BFRocketSim: RocketSim::Init fehlgeschlagen (unbekannte Ausnahme).");
		return false;
	}
	bInitialized = true;
	OutError.Reset();
	return true;
}

bool BFRS::IsInitialized()
{
	return bInitialized;
}

void BFRS::SetBallMassScale(float Scale)
{
	GBallMassScale = FMath::IsNaN(Scale) ? 1.0f : FMath::Clamp(Scale, 0.5f, 3.0f);
}

float BFRS::GetBallMassScale()
{
	return GBallMassScale;
}

void BFRS::SetGravityScale(float Scale)
{
	GGravityScale = FMath::IsNaN(Scale) ? 1.0f : FMath::Clamp(Scale, 0.8f, 1.5f);
}

float BFRS::GetGravityScale()
{
	return GGravityScale;
}

void BFRS::SetBallHitScale(float Scale)
{
	GBallHitScale = FMath::IsNaN(Scale) ? 1.0f : FMath::Clamp(Scale, 0.3f, 1.5f);
}

float BFRS::GetBallHitScale()
{
	return GBallHitScale;
}

void BFRS::SetHitboxMode(int32 Mode)
{
	GHitboxMode = (Mode == 0) ? 0 : ((Mode == 2) ? 2 : 1);
}

int32 BFRS::GetHitboxMode()
{
	return GHitboxMode;
}

bool BFRS::GetEffectiveMutatorConfig(int32 ArenaHandle, FBFRSMutatorConfig& Out)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry) return false;
	const RocketSim::MutatorConfig& Mut = Entry->Arena->GetMutatorConfig();
	Out.Gravity = VecToFVector(Mut.gravity);
	Out.BallMass = Mut.ballMass;
	Out.BallRadius = Mut.ballRadius;
	Out.BallDrag = Mut.ballDrag;
	Out.BallMaxSpeed = Mut.ballMaxSpeed;
	Out.BallWorldFriction = Mut.ballWorldFriction;
	Out.BallWorldRestitution = Mut.ballWorldRestitution;
	Out.GoalBaseThresholdY = Mut.goalBaseThresholdY;
	Out.BallHitExtraForceScale = Mut.ballHitExtraForceScale;
	Out.CarMass = Mut.carMass;
	Out.CarWorldFriction = Mut.carWorldFriction;
	Out.CarWorldRestitution = Mut.carWorldRestitution;
	Out.JumpAccel = Mut.jumpAccel;
	Out.JumpImmediateForce = Mut.jumpImmediateForce;
	Out.BoostAccelGround = Mut.boostAccelGround;
	Out.BoostAccelAir = Mut.boostAccelAir;
	Out.BoostUsedPerSecond = Mut.boostUsedPerSecond;
	Out.CarSpawnBoostAmount = Mut.carSpawnBoostAmount;
	Out.bDemoEnabled = Mut.demoMode != RocketSim::DemoMode::DISABLED;
	return true;
}

bool BFRS::SetDemoEnabled(int32 ArenaHandle, bool bEnabled)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry) return false;
	RocketSim::MutatorConfig Mut = Entry->Arena->GetMutatorConfig();
	Mut.demoMode = bEnabled ? RocketSim::DemoMode::NORMAL : RocketSim::DemoMode::DISABLED;
	Entry->Arena->SetMutatorConfig(Mut);
	return true;
}

int32 BFRS::CreateArena(float TickRate, FString* OutError)
{
	if (!bInitialized)
	{
		if (OutError) *OutError = TEXT("BFRocketSim: Nicht initialisiert (Init zuerst aufrufen).");
		return -1;
	}
	RocketSim::Arena* Arena = nullptr;
	try
	{
		// noBallRot explizit false (ArenaConfig-Standard ist true): P7
		// verlangt sichtbare Ballrotation; die Ball-Rotation wird dann
		// von RocketSim aktualisiert statt eingefroren zu bleiben.
		RocketSim::ArenaConfig Config;
		Config.noBallRot = false;
		// P13: Arena im Originalmass (BF: FieldHalfLength 5120,
		// FieldHalfWidth 4096, Torrueckwand +-6000). RS.x = -BF.Y, RS.y = BF.X.
		// Bounds = RL-Defaults (5600/6000) mal GArenaScale (1,0); Z bis 2200
		// (RL-Default, ueber der Decke 2048).
		Config.minPos = RocketSim::Vec(-5600.f * GArenaScale, -6000.f * GArenaScale, 0.f);
		Config.maxPos = RocketSim::Vec( 5600.f * GArenaScale,  6000.f * GArenaScale, 2200.f);
		// P13: Custom-Boost-Pads = BFConfig::BoostPadDefs (Basis mal GArenaScale),
		// hier gespiegelt (BFRocketSim darf BFConfig nicht einbinden).
		// RS-Koordinaten: x = -BF.Y, y = BF.X, z = 70. Reihenfolge: 6 grosse,
		// dann 28 kleine - wie BFSim::Setup.
		Config.useCustomBoostPads = true;
		Config.customBoostPads = {
			{RocketSim::Vec( 3072.f * GArenaScale, -4096.f * GArenaScale, 70.f), true},
			{RocketSim::Vec(-3072.f * GArenaScale, -4096.f * GArenaScale, 70.f), true},
			{RocketSim::Vec( 3584.f * GArenaScale, 0.f, 70.f), true},
			{RocketSim::Vec(-3584.f * GArenaScale, 0.f, 70.f), true},
			{RocketSim::Vec( 3072.f * GArenaScale,  4096.f * GArenaScale, 70.f), true},
			{RocketSim::Vec(-3072.f * GArenaScale,  4096.f * GArenaScale, 70.f), true},
			{RocketSim::Vec(0.f, -4240.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(1792.f * GArenaScale, -4184.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-1792.f * GArenaScale, -4184.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 940.f * GArenaScale, -3308.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-940.f * GArenaScale, -3308.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(0.f, -2816.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 3584.f * GArenaScale, -2484.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-3584.f * GArenaScale, -2484.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 1788.f * GArenaScale, -2300.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-1788.f * GArenaScale, -2300.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 2048.f * GArenaScale, -1036.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-2048.f * GArenaScale, -1036.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(0.f, -1024.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(1024.f * GArenaScale, 0.f, 70.f), false},
			{RocketSim::Vec(-1024.f * GArenaScale, 0.f, 70.f), false},
			{RocketSim::Vec(0.f, 1024.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 2048.f * GArenaScale,  1036.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-2048.f * GArenaScale,  1036.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 1788.f * GArenaScale,  2300.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-1788.f * GArenaScale,  2300.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 3584.f * GArenaScale,  2484.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-3584.f * GArenaScale,  2484.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(0.f,  2816.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 940.f * GArenaScale,  3308.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-940.f * GArenaScale,  3308.f * GArenaScale, 70.f), false},
			{RocketSim::Vec( 1792.f * GArenaScale,  4184.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(-1792.f * GArenaScale,  4184.f * GArenaScale, 70.f), false},
			{RocketSim::Vec(0.f,  4240.f * GArenaScale, 70.f), false},
		};
		Arena = RocketSim::Arena::Create(RocketSim::GameMode::SOCCAR, Config, TickRate);
	}
	catch (const std::exception& E)
	{
		if (OutError) *OutError = FString(TEXT("BFRocketSim: Arena::Create fehlgeschlagen: ")) + UTF8_TO_TCHAR(E.what());
		return -1;
	}
	if (!Arena)
	{
		if (OutError) *OutError = TEXT("BFRocketSim: Arena::Create lieferte nullptr.");
		return -1;
	}
	// P9-Testknopf Ballmasse + P11-5-Testknopf Schwerkraft + P11-7
	// Balltreffer: NACH Arena::Create und VOR dem ersten Step /
	// Hinzufuegen der Autos setzen (SetMutatorConfig setzt den Ball
	// neu auf - daher bewusst vor AddCar). Alle Werte in EINEM
	// GetMutatorConfig/SetMutatorConfig-Aufruf, zusammen mit
	// goalBaseThresholdY (P11-6). Beschleunigung, Bremsen, Boost
	// und carMass bleiben unveraendert. ballHitExtraForceScale wird
	// IMMER gesetzt (auch bei 1.0, da der Aufruf wegen der Torlinie
	// ohnehin immer laeuft).
	const bool bBallMassChanged = !FMath::IsNearlyEqual(GBallMassScale, 1.0f, 0.001f);
	const bool bGravityChanged = !FMath::IsNearlyEqual(GGravityScale, 1.0f, 0.001f);
	// P13: goalBaseThresholdY MUSS immer mitgesetzt werden (Torlinie
	// 5120 + 4,25 = 5124,25); setzt den Wert explizit statt auf den
	// RL-Default zu vertrauen. Daher immer ein SetMutatorConfig-Aufruf;
	// ballMass/gravity nur bei Skala != 1.
	{
		RocketSim::MutatorConfig Mut = Arena->GetMutatorConfig();
		if (bBallMassChanged) Mut.ballMass = RocketSim::RLConst::BALL_MASS_BT * GBallMassScale;
		if (bGravityChanged) Mut.gravity = RocketSim::Vec(0.f, 0.f, RocketSim::RLConst::GRAVITY_Z * GGravityScale);
		Mut.goalBaseThresholdY = 5120.f * GArenaScale + 4.25f; // BFConfig::GoalBaseThresholdY (5124,25)
		Mut.ballHitExtraForceScale = GBallHitScale; // P11-7: immer (Standard 1.0 = RL-Wert)
		Arena->SetMutatorConfig(Mut);
	}
	const int32 Handle = NextHandle++;
	FArenaEntry Entry;
	Entry.Arena = Arena;
	Arenas.Add(Handle, Entry);
	// Callbacks fuehren den Handle als userInfo (stabil, TMap-Adressen nicht).
	Arena->SetGoalScoreCallback(OnGoalScore, reinterpret_cast<void*>(static_cast<uintptr_t>(Handle)));
	Arena->SetCarBumpCallback(OnCarBump, reinterpret_cast<void*>(static_cast<uintptr_t>(Handle)));
	return Handle;
}

int32 BFRS::AddOctaneCar(int32 ArenaHandle, int32 Team, int32 Slot, int32 HitboxClass)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry) return -1;
	RocketSim::Car* Car = nullptr;
	if (GHitboxMode == 2)
	{
		// P12g Modus 2: formnahe, einfache konvexe Huelle aus dem Seitenprofil
		// (gilt fuer alle Autos). Keine Box-Kinder; hitboxSize/-Offset tragen
		// nur die Diagnose-Bounding-Box. Raeder und uebrige Konfiguration
		// bleiben Octane; Traegheit wie Modus 1 auf die Octane-Hitbox
		// festgesetzt (nur Kontakte aendern sich).
		RocketSim::CarConfig Cfg = RocketSim::CAR_CONFIG_OCTANE;
		Cfg.hitboxSize = RocketSim::Vec(133.f, 68.f, 33.7f);
		Cfg.hitboxPosOffset = RocketSim::Vec(13.9f, 0.f, 18.25f);
		Cfg.numExtraHitboxes = 0;
		Cfg.numHullPoints = 0;
		for (int32 i = 0; i < GShapeHullProfileCount * 2 && Cfg.numHullPoints < RocketSim::CarConfig::MAX_HULL_POINTS; ++i)
		{
			const FShapeHullPoint& P = GShapeHullProfile[i / 2];
			const float Y = (i % 2 == 0) ? -P.HalfY : P.HalfY;
			Cfg.hullPoints[Cfg.numHullPoints++] = RocketSim::Vec(P.X, Y, P.Z);
		}
		Car = Entry->Arena->AddCar(Team == 0 ? RocketSim::Team::BLUE : RocketSim::Team::ORANGE, Cfg);
		PinOctaneInertia(Car);
	}
	else if (GHitboxMode == 1)
	{
		// P11-3 Modus 1: Octane-Konfiguration kopieren, nur Hitbox
		// vergroessern (Raeder/Konfiguration unveraendert; carMass etc.
		// kommen aus der Kopie, keine Physikwerte geaendert).
		RocketSim::CarConfig Cfg = RocketSim::CAR_CONFIG_OCTANE;
		Cfg.hitboxSize = RocketSim::Vec(209.f, 116.6f, 57.1f);
		Cfg.hitboxPosOffset = RocketSim::Vec(13.876f, 0.f, 43.95f);
		Car = Entry->Arena->AddCar(Team == 0 ? RocketSim::Team::BLUE : RocketSim::Team::ORANGE, Cfg);
		// P11-7: Bewusste Abweichung von RocketSim: die groessere Hitbox
		// (209x116,6x57,1) soll die Octane-Traegheit behalten (RL berechnet
		// sie aus der kleineren Octane-Hitbox). Sonst wirkt das Auto bei
		// Balltreffern wie ein anderer Typ (gemessen: |angVel| 0,07 statt
		// 0,89 rad/s).
		PinOctaneInertia(Car);
	}
	else
	{
		// Hitbox-Klasse mit eigener Box, Raedern, Federung und Traegheit (wie RL).
		const RocketSim::CarConfig* const Classes[] = {
			&RocketSim::CAR_CONFIG_OCTANE, &RocketSim::CAR_CONFIG_DOMINUS, &RocketSim::CAR_CONFIG_PLANK,
			&RocketSim::CAR_CONFIG_BREAKOUT, &RocketSim::CAR_CONFIG_HYBRID, &RocketSim::CAR_CONFIG_MERC };
		const int32 Class = (HitboxClass >= 0 && HitboxClass < UE_ARRAY_COUNT(Classes)) ? HitboxClass : 0;
		Car = Entry->Arena->AddCar(Team == 0 ? RocketSim::Team::BLUE : RocketSim::Team::ORANGE, *Classes[Class]);
	}
	if (!Car) return -1;
	// Start in RS-Koordinaten: Blue y < 0, Orange y > 0, Slot versetzt x.
	const float Y = (Team == 0 ? -1.f : 1.f) * 2000.f;
	const float X = (Slot % 2 == 0 ? -1.f : 1.f) * 1000.f;
	RocketSim::CarState State;
	State.pos = RocketSim::Vec(X, Y, 17.f);
	State.rotMat = RocketSim::RotMat::GetIdentity();
	State.vel = RocketSim::Vec(0.f, 0.f, 0.f);
	State.angVel = RocketSim::Vec(0.f, 0.f, 0.f);
	Car->SetState(State);
	Entry->Cars.Add(Car);
	return Entry->Cars.Num() - 1;
}

bool BFRS::GetCarWheels(int32 ArenaHandle, int32 CarIndex, FVector& OutFront, FVector& OutRear)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	const RocketSim::CarConfig& Cfg = Entry->Cars[CarIndex]->config;
	OutFront = FVector(Cfg.frontWheels.connectionPointOffset.x, Cfg.frontWheels.connectionPointOffset.y, Cfg.frontWheels.wheelRadius);
	OutRear = FVector(Cfg.backWheels.connectionPointOffset.x, Cfg.backWheels.connectionPointOffset.y, Cfg.backWheels.wheelRadius);
	return true;
}

bool BFRS::RemoveCar(int32 ArenaHandle, int32 CarIndex)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	const uint32_t Id = Entry->Cars[CarIndex]->id;
	if (!Entry->Arena->RemoveCar(Id)) return false;
	Entry->Cars.RemoveAt(CarIndex);
	return true;
}

bool BFRS::SetCarState(int32 ArenaHandle, int32 CarIndex, const FVector& Position, const FQuat& Rotation,
	const FVector& Velocity, const FVector& AngularVelocity, float Boost)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	RocketSim::CarState State;
	State.pos = FVectorToVec(Position);
	State.rotMat = QuatToRotMat(Rotation);
	State.vel = FVectorToVec(Velocity);
	State.angVel = FVectorToVec(AngularVelocity);
	State.boost = Boost;
	Entry->Cars[CarIndex]->SetState(State);
	return true;
}

void BFRS::SetCarInput(int32 ArenaHandle, int32 CarIndex, float Throttle, float Steer,
	float Pitch, float Yaw, float Roll, bool Jump, bool Boost, bool Handbrake)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return;
	RocketSim::CarControls& C = Entry->Cars[CarIndex]->controls;
	C.throttle = Throttle;
	C.steer = Steer;
	C.pitch = Pitch;
	C.yaw = Yaw;
	C.roll = Roll;
	C.jump = Jump;
	C.boost = Boost;
	C.handbrake = Handbrake;
	C.ClampFix();
}

void BFRS::Step(int32 ArenaHandle, int32 Ticks)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || Ticks < 1) return;
	// Pad-Pickups meldet RocketSim nicht: Aktivitaet vor/nach dem Schritt
	// vergleichen (aktiv -> inaktiv = abgeholt, prevLockedCarID = Auto).
	TArray<bool> PadWasActive;
	PadWasActive.Reserve((int32)Entry->Arena->GetBoostPads().size());
	for (const RocketSim::BoostPad* Pad : Entry->Arena->GetBoostPads())
	{
		PadWasActive.Add(Pad->GetState().isActive);
	}
	Entry->Arena->Step(Ticks);
	const std::vector<RocketSim::BoostPad*>& Pads = Entry->Arena->GetBoostPads();
	for (int32 i = 0; i < (int32)Pads.size() && i < PadWasActive.Num(); ++i)
	{
		const RocketSim::BoostPadState State = Pads[i]->GetState();
		if (PadWasActive[i] && !State.isActive && State.prevLockedCarID != 0)
		{
			FBFRSArenaEvent Ev;
			Ev.Type = EBFRSArenaEventType::PadPickup;
			Ev.PadIndex = i;
			for (int32 c = 0; c < Entry->Cars.Num(); ++c)
			{
				if (Entry->Cars[c]->id == State.prevLockedCarID)
				{
					Ev.CarIndex = c;
					Ev.Team = (Entry->Cars[c]->team == RocketSim::Team::BLUE) ? 0 : 1;
					break;
				}
			}
			Entry->PendingEvents.Add(Ev);
		}
	}
}

bool BFRS::GetCarState(int32 ArenaHandle, int32 CarIndex, FBFRSMappedCar& Out)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	const RocketSim::CarState S = Entry->Cars[CarIndex]->GetState();
	Out.Position = VecToFVector(S.pos);
	Out.Rotation = RotMatToQuat(S.rotMat);
	Out.Velocity = VecToFVector(S.vel);
	Out.AngularVelocity = VecToFVector(S.angVel);
	Out.Boost = S.boost;
	Out.IsOnGround = S.isOnGround;
	Out.IsSupersonic = S.isSupersonic;
	Out.IsBoosting = S.isBoosting;
	Out.HasJumped = S.hasJumped;
	Out.HasFlipped = S.hasFlipped;
	Out.IsDemoed = S.isDemoed;
	Out.BallHitValid = S.ballHitInfo.isValid;
	Out.BallHitTick = S.ballHitInfo.tickCountWhenHit;
	Out.BallHitPos = VecToFVector(S.ballHitInfo.ballPos);
	Out.BallHitRelativePos = VecToFVector(S.ballHitInfo.relativePosOnBall);
	Out.BallHitExtraVel = VecToFVector(S.ballHitInfo.extraHitVel);
	return true;
}

bool BFRS::GetCarInvInertiaDiag(int32 ArenaHandle, int32 CarIndex, FVector& OutInvInertiaDiag)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	const btVector3 Inv = Entry->Cars[CarIndex]->_rigidBody.getInvInertiaDiagLocal();
	OutInvInertiaDiag = FVector(Inv.x(), Inv.y(), Inv.z());
	return true;
}

bool BFRS::GetCarHitbox(int32 ArenaHandle, int32 CarIndex, FVector& OutSize, FVector& OutPosOffset)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	OutSize = VecToFVector(Entry->Cars[CarIndex]->config.hitboxSize);
	OutPosOffset = VecToFVector(Entry->Cars[CarIndex]->config.hitboxPosOffset);
	return true;
}

bool BFRS::GetCarExtraHitboxes(int32 ArenaHandle, int32 CarIndex, TArray<FVector>& OutSizes, TArray<FVector>& OutOffsets)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	const RocketSim::CarConfig& Cfg = Entry->Cars[CarIndex]->config;
	OutSizes.Reset();
	OutOffsets.Reset();
	const int32 Count = FMath::Clamp(Cfg.numExtraHitboxes, 0, RocketSim::CarConfig::MAX_EXTRA_HITBOXES);
	for (int32 i = 0; i < Count; ++i)
	{
		OutSizes.Add(VecToFVector(Cfg.extraHitboxSizes[i]));
		OutOffsets.Add(VecToFVector(Cfg.extraHitboxOffsets[i]));
	}
	return true;
}

bool BFRS::GetCarHullPoints(int32 ArenaHandle, int32 CarIndex, TArray<FVector>& OutPoints)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || CarIndex < 0 || CarIndex >= Entry->Cars.Num()) return false;
	const RocketSim::CarConfig& Cfg = Entry->Cars[CarIndex]->config;
	OutPoints.Reset();
	const int32 Count = FMath::Clamp(Cfg.numHullPoints, 0, RocketSim::CarConfig::MAX_HULL_POINTS);
	for (int32 i = 0; i < Count; ++i)
	{
		OutPoints.Add(VecToFVector(Cfg.hullPoints[i]));
	}
	return true;
}

bool BFRS::GetBallState(int32 ArenaHandle, FBFRSBall& Out)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry) return false;
	const RocketSim::BallState S = Entry->Arena->ball->GetState();
	Out.Position = VecToFVector(S.pos);
	Out.Rotation = RotMatToQuat(S.rotMat);
	Out.Velocity = VecToFVector(S.vel);
	Out.AngularVelocity = VecToFVector(S.angVel);
	return true;
}

bool BFRS::SetBallState(int32 ArenaHandle, const FVector& Position, const FQuat& Rotation,
	const FVector& Velocity, const FVector& AngularVelocity)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry || !Entry->Arena->ball) return false;
	RocketSim::BallState State;
	State.pos = FVectorToVec(Position);
	State.rotMat = QuatToRotMat(Rotation);
	// Bullet-Body schlaeft bei exakt 0 Geschwindigkeit: Ein mit Vel 0
	// teleportierter Ball wuerde sonst gar nicht fallen (gemessen: VelZ
	// bleibt 0.0). Darum bei 0-Geschwindigkeit einen winzigen
	// Abwaertsimpuls (-1 uu/s) setzen - der weckt den Body und ist
	// fuer alle Messungen (<= 2 uu/s^2 Bias) irrelevant.
	FVector WakeVel = Velocity;
	if (WakeVel.SizeSquared() == 0.f) WakeVel.Z -= 1.f;
	State.vel = FVectorToVec(WakeVel);
	State.angVel = FVectorToVec(AngularVelocity);
	Entry->Arena->ball->SetState(State);
	return true;
}

bool BFRS::GetPads(int32 ArenaHandle, TArray<FBFRSBoostPad>& Out)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry) return false;
	Out.Reset();
	for (const RocketSim::BoostPad* Pad : Entry->Arena->GetBoostPads())
	{
		FBFRSBoostPad P;
		P.Position = VecToFVector(Pad->config.pos);
		P.Big = Pad->config.isBig;
		const RocketSim::BoostPadState State = Pad->GetState();
		P.Active = State.isActive;
		P.Cooldown = State.cooldown;
		Out.Add(P);
	}
	return true;
}

void BFRS::ResetPads(int32 ArenaHandle)
{
	FArenaEntry* Entry = FindArena(ArenaHandle);
	if (!Entry) return;
	for (RocketSim::BoostPad* Pad : Entry->Arena->GetBoostPads())
	{
		RocketSim::BoostPadState State;
		State.isActive = true;
		State.cooldown = 0.f;
		State.curLockedCar = nullptr;
		State.prevLockedCarID = 0;
		Pad->SetState(State);
	}
}

void BFRS::ConsumeEvents(int32 ArenaHandle, TArray<FBFRSArenaEvent>& Out)
{
	FArenaEntry* Entry = Arenas.Find(ArenaHandle);
	Out.Reset();
	if (!Entry) return;
	Out = Entry->PendingEvents;
	Entry->PendingEvents.Reset();
}

void BFRS::DestroyArena(int32 ArenaHandle)
{
	FArenaEntry* Entry = Arenas.Find(ArenaHandle);
	if (!Entry) return;
	delete Entry->Arena; // Arena besitzt Cars und Ball.
	Arenas.Remove(ArenaHandle);
}

void BFRS::ResetAll()
{
	for (auto& Pair : Arenas)
	{
		delete Pair.Value.Arena;
	}
	Arenas.Empty();
}

