#pragma once
#include "CoreMinimal.h"
#include "BFProfile.h"

// Zentrale Spielwerte (Unreal: 1 Einheit = 1 cm, Z = Hoch).
// Portiert aus dem Startmaterial (src/config.gd und src/physics/*), die dort
// dokumentierten Rocket-League-Werte in cm/s^2. 1 uu = 1 cm.
namespace BFConfig
{
	// Arena (X = Laenge mit Toren bei +-FieldHalfLength, Y = Breite, Z = Hoehe)
	// Eine Quelle: Basismaesse (REFERENZWERTE.md) mal Scale. P13 (Nutzerauftrag
	// 28.12.2026): zurueck auf das RL-Originalmass (Faktor 1,0); die frueheren
	// P11-6/P11-7-15-%-Skalen sind aufgehoben (RocketSim-Patch und Mesh
	// s115_h115 zurueckgenommen, jetzt s100_h100). Torhoehe war nie skaliert.
	// P14 (28.12.2026): Form an RL angepasst - Ecken = 45-Grad-Ebenen mit
	// Uebergangsrundungen (nicht mehr Viertelkreis), Toroeffnung exakt
	// RL-Tormund, Wand-Decke-Rampe Radius 512.
	constexpr float ArenaHorizontalScale = 1.0f;
	constexpr float ArenaVerticalScale   = 1.0f;
	constexpr float FieldHalfLengthBase = 5120.f;  // 102,4 m
	constexpr float FieldHalfWidthBase  = 4096.f;  // 81,92 m
	constexpr float GoalHalfWidthBase   = 892.755f; // 17,8551 m
	constexpr float GoalDepthBase       = 880.f;   // 8,8 m
	constexpr float CornerCutBase       = 1152.f;  // 45-Grad-Ecke schneidet 11,52 m je Wand ab
	constexpr float CornerJointRadiusBase = 900.f; // Uebergangsrundung Wand -> Eckebene (ca. 900)
	constexpr float CornerSumBase       = 8064.f;  // 45-Grad-Ecken |X|+|Y| = 80,64 m
	constexpr float FieldHalfLength = FieldHalfLengthBase * ArenaHorizontalScale; // 5120
	constexpr float FieldHalfWidth  = FieldHalfWidthBase * ArenaHorizontalScale;  // 4096
	constexpr float FieldHeight     = 2048.f * ArenaVerticalScale; // 2048 uu
	constexpr float GoalHalfWidth   = GoalHalfWidthBase * ArenaHorizontalScale;   // 892,755
	constexpr float GoalHeight      = 642.775f; // 6,42775 m - unveraendert
	constexpr float GoalDepth       = GoalDepthBase * ArenaHorizontalScale;        // 880
	constexpr float CornerCut       = CornerCutBase * ArenaHorizontalScale;        // 1152
	constexpr float CornerJointRadius = CornerJointRadiusBase * ArenaHorizontalScale; // 900
	constexpr float CornerSum       = CornerSumBase * ArenaHorizontalScale;       // 8064
	// P14: Geometrie der gefasten Ecken (s. BFArenaGeometry.cpp): Tangenten-
	// abschnitt t = r*(sqrt2-1) = 372,792; Tangenzpunkte der geraden Waende.
	inline float CornerTangentLength() { return CornerJointRadius * (FMath::Sqrt(2.f) - 1.f); }
	inline float SideWallTangentX() { return FieldHalfLength - CornerCut - CornerTangentLength(); } // 3595,208
	inline float EndWallTangentY() { return FieldHalfWidth - CornerCut - CornerTangentLength(); }  // 2571,208
	// R2 (Nutzerfeedback Pfostenfuss wie RL-Referenz, eigene Modellierung):
	// Torrahmen-Sichtmasse (BFArena.cpp BuildGoalFrameMesh/LedMesh) und
	// Passung der Sicht-Rampe (BFArenaGeometry.cpp BuildVisualFloorWallRamps).
	// P14: lichte Innenmasse des Rahmens = RL-Tormund (GoalHalfWidth x GoalHeight);
	// das Band liegt jetzt vollstaendig ausserhalb der Oeffnung.
	constexpr float GoalFrameBand = 90.f;              // Rahmenbreite
	constexpr float GoalFrameCornerRadius = 130.f;     // innerer Eckenradius
	constexpr float GoalFrameOuterY = GoalHalfWidth + GoalFrameBand; // 982,755
	constexpr float GoalFrameFootRadius = 130.f;       // Flare des Pfostenfusses nach aussen (Y-Z-Ebene)
	constexpr float GoalFrameFootOuterY = GoalFrameOuterY + GoalFrameFootRadius; // 1112,755

	// RocketSim-Mutator: Tor-Erkennung an der Torlinie (FieldHalfLength + 4,25).
	constexpr float GoalBaseThresholdY = FieldHalfLength + 4.25f; // 5124,25

	// Ball
	constexpr float BallRadius      = 91.25f;   // 0,9125 m
	constexpr float BallMass        = 30.f;
	// Testknopf Ballmasse (P9): Skalierung der RocketSim-Ballmasse
	// (ballMass = RLConst::BALL_MASS_BT * Scale = 30 * Scale). Standard
	// 1.0 = RL-Referenz (Ballmasse 30). Per -bf.BallMassScale=<0.5..3.0>
	// ueberschreibbar (reine Physik-Einstellung, keine Sicht-Skalierung).
	constexpr float BallMassScale   = 1.0f;
	// Testknopf Lenkung (P9-Fahrtest-Feedback 7): Skalierung des Steer-
	// Eingabewerts in FBFPhysicsRocketSim::SetCarInput (geklemmt 0.5..2.0,
	// auf -1..1 nach der Skalierung). Standard 1.0 = RL-Referenz.
	// Per -bf.SteerScale=<0.5..2.0> ueberschreibbar; Legacy unveraendert.
	constexpr float SteerScale      = 1.0f;
	// Testknopf Schwerkraft (P11-5): Skalierung von
	// MutatorConfig.gravity (RLConst::GRAVITY_Z * Scale, geklemmt
	// 0.8..1.5). Standard 1.0 = RL-Referenz. Per
	// -bf.GravityScale=<0.8..1.5> ueberschreibbar; wirkt auf Auto
	// und Ball, nicht auf Beschleunigung/Bremsen/Boost/carMass.
	constexpr float GravityScale    = 1.0f;
	// Testknopf Balltreffer (P11-7): Skalierung von
	// MutatorConfig.ballHitExtraForceScale (geklemmt 0.3..1.5).
	// Standard 1.0 = RL-Referenz. Per -bf.BallHitScale=<0.3..1.5>
	// ueberschreibbar; wirkt nur auf die Zusatzkraft bei Auto-Ball-
	// Treffern, nicht auf Masse/Schwerkraft/Rueckprall.
	constexpr float BallHitScale    = 1.0f;
	constexpr float BallGravity     = 650.f;     // RL-Gravitation 650 uu/s^2 (RLBot/RocketSim)
	constexpr float BallRestitution = 0.60f;    // RL-Ball-Restitution
	constexpr float BallAirDrag     = 0.0305f;  // lineare Luftdaempfung (RL-Richtwert)
	constexpr float BallRollFriction = 60.f;    // Rollreibung am Boden (cm/s^2)
	constexpr float BallMaxSpeed    = 6000.f;   // ball_body.gd
	constexpr float BallMaxAngSpeed = 6.f;

	// Fahrzeug (car_body.gd, dokumentierte Werte)
	constexpr float CarLength = 118.f;
	constexpr float CarWidth  = 84.f;
	constexpr float CarHeight = 36.f;
	constexpr float CarMass   = 180.f;
	constexpr float CarGravity = 650.f;
	constexpr float EngineAccel0 = 1600.f;
	constexpr float EngineAccel14 = 160.f;
	constexpr float EngineSpeedFull = 1400.f;
	constexpr float MaxSpeed = 1410.f;
	constexpr float BoostMaxSpeed = 2300.f;
	constexpr float SupersonicSpeed = 2200.f;
	constexpr float BrakeAccel = 3500.f;
	constexpr float CoastDecel = 525.f;
	constexpr float ReverseMax = 1410.f;
	constexpr float MaxSteer = 0.55f;
	constexpr float SteerSpeedFalloff = 0.045f;
	constexpr float JumpImpulse = 291.667f;
	constexpr float JumpHoldAccel = 1458.333f;
	constexpr float JumpHoldTime = 0.2f;
	constexpr float DoubleJumpMaxDelay = 1.25f;
	constexpr float FlipImpulse = 500.f;
	constexpr float FlipImpulseBack = 533.333f;
	constexpr float FlipTime = 0.65f;
	constexpr float AirTorquePitch = 156.f;
	constexpr float AirTorqueYaw = 287.f;
	constexpr float AirTorqueRoll = 875.f;
	constexpr float MaxAngSpeed = 5.5f;
	constexpr float BoostAccelGround = 991.666f;
	constexpr float BoostAccelAir = 1058.333f;
	constexpr float BoostConsume = 33.3f;
	constexpr float BoostMax = 100.f;
	constexpr float BoostStart = 33.3f;
	constexpr float CarRestOffset = 18.f; // halbe Fahrzeughoehe (CarHeight/2): Raeder stehen auf dem Boden

	// Octane-Sichtmodell / RocketSim-Hitbox (REFERENZWERTE.md, Quelle S):
	// Lokale Achsen: X = vorwaerts, Y = rechts, Z = hoch. Ursprung = Sim-Pos.
	// Die Physik bleibt unveraendert: Legacy nutzt oben CarLength/CarWidth/
	// CarHeight um Pos (CarRestOffset 18); diese Konstanten dienen nur dem
	// Sichtmodell (BFCarActor) und der bf.ShowHitbox-Debug-Zeichnung.
	constexpr float OctaneHitboxLength = 120.507f;
	constexpr float OctaneHitboxWidth = 86.699f;
	constexpr float OctaneHitboxHeight = 38.659f;
	constexpr float OctaneHitboxOffsetX = 13.876f; // Hitbox-Mittel vorwaerts
	constexpr float OctaneHitboxOffsetZ = 20.755f; // Hitbox-Mittel hoch
	// Kamera-Orbitzentrum: siehe BFCameraOrbitCenter unten (nach CarVisualScale).
	constexpr float OctaneHitboxMinX = OctaneHitboxOffsetX - OctaneHitboxLength * 0.5f; // -46.378
	constexpr float OctaneHitboxMaxX = OctaneHitboxOffsetX + OctaneHitboxLength * 0.5f; // +74.130
	constexpr float OctaneHitboxHalfWidth = OctaneHitboxWidth * 0.5f; // +/-43.350
	constexpr float OctaneHitboxMinZ = OctaneHitboxOffsetZ - OctaneHitboxHeight * 0.5f; // +1.425
	constexpr float OctaneHitboxMaxZ = OctaneHitboxOffsetZ + OctaneHitboxHeight * 0.5f; // +40.085
	constexpr float OctaneFloorZ = -17.01f; // Boden relativ zum Sim-Ursprung
	// Raeder (Achse entlang Y): Mitte lokal Z = Radius + OctaneFloorZ.
	constexpr float OctaneWheelFrontRadius = 12.5f;
	constexpr float OctaneWheelFrontX = 51.25f;
	constexpr float OctaneWheelFrontY = 25.9f;
	constexpr float OctaneWheelRearRadius = 15.f;
	constexpr float OctaneWheelRearX = -33.75f;
	constexpr float OctaneWheelRearY = 29.5f;
	constexpr float OctaneWheelWidth = 14.f; // 2 * HALF_WIDE aus tools/art/gen_car_v2.py

	// Hitbox-Klassen (nur Hitbox-Modus 0): jedes Auto traegt eine davon
	// (FBFCarModel::Hitbox). Werte = CAR_CONFIG_* der RocketSim-Bibliothek,
	// geprueft in Adapter.CarHitboxes; FloorZ dort gemessen (Ruhelage).
	// tools/art/hitbox.py liest die Zeilen: je Klasse eine Zeile, nur Zahlen.
	struct FBFHitbox
	{
		float Length, Width, Height, OffsetX, OffsetZ;
		float FrontRadius, FrontX, FrontY;
		float RearRadius, RearX, RearY;
		float FloorZ; // Boden relativ zum Sim-Ursprung
	};
	constexpr int32 HitboxClassCount = 6;
	inline constexpr FBFHitbox HitboxClasses[HitboxClassCount] = {
		{ 120.507f, 86.699f, 38.659f, 13.876f, 20.755f, 12.5f, 51.25f, 25.9f, 15.0f, -33.75f, 29.5f, -17.01f }, // 0 octane
		{ 130.427f, 85.780f, 33.800f, 9.000f, 15.750f, 12.0f, 50.30f, 31.1f, 13.5f, -34.75f, 33.0f, -17.07f }, // 1 dominus
		{ 131.320f, 87.170f, 31.894f, 9.009f, 12.094f, 12.5f, 49.97f, 27.8f, 17.0f, -35.43f, 20.28f, -18.67f }, // 2 plank
		{ 133.992f, 83.021f, 32.800f, 12.500f, 11.750f, 13.5f, 51.50f, 26.67f, 15.0f, -35.75f, 35.0f, -18.36f }, // 3 breakout
		{ 129.519f, 84.688f, 36.659f, 13.876f, 20.755f, 12.5f, 51.25f, 25.9f, 15.0f, -34.00f, 29.5f, -17.03f }, // 4 hybrid
		{ 123.220f, 79.210f, 44.159f, 11.376f, 21.505f, 15.0f, 51.25f, 25.9f, 15.0f, -33.75f, 29.5f, -18.81f }, // 5 merc
	};
	inline const FBFHitbox& BFGetHitbox(int32 Class)
	{
		return HitboxClasses[(Class >= 0 && Class < HitboxClassCount) ? Class : 0];
	}
	// P11-3: Hitbox Modus 1 (-bf.HitboxMode=1, custom-Profil) - passend zum
	// x1,10-Sichtmodell: 209 x 116,6 x 57,1 uu, Versatz (13,876/0/43,95).
	// Unterkante 15,4 uu ueber SimPos (14 uu ueber Octane-Unterkante gegen
	// Rampen-Schleifen), Oberkante 72,5 uu ueber SimPos (= 89,5 ueber dem
	// Boden = Skalierungsdach). Raeder bleiben Octane. Modus 0 = Octane
	// (oben), Modus 2 = formnahe konvexe Huelle (BFGetShapeHullProfile;
	// seit P12m waehlbar per -bf.HitboxMode=2, rl_nah-Standard ist wieder
	// Modus 0 = Octane). Nur RocketSim; Legacy nutzt eigene Konstanten.
	// HitboxModeDefault bleibt der bisherige Ein-Box-Standard fuer custom
	// und Rueckfallpfade (Tests).
	constexpr int32 HitboxModeDefault = 1;
	constexpr float VisualHitboxLength = 209.f;
	constexpr float VisualHitboxWidth = 116.6f;
	constexpr float VisualHitboxHeight = 57.1f;
	constexpr float VisualHitboxOffsetX = 13.876f;
	constexpr float VisualHitboxOffsetY = 0.0f;
	constexpr float VisualHitboxOffsetZ = 43.95f;
	constexpr float VisualHitboxMinX = VisualHitboxOffsetX - VisualHitboxLength * 0.5f; // -90.624
	constexpr float VisualHitboxMaxX = VisualHitboxOffsetX + VisualHitboxLength * 0.5f; // +118.376
	constexpr float VisualHitboxHalfWidth = VisualHitboxWidth * 0.5f; // +/-58.3
	constexpr float VisualHitboxMinZ = VisualHitboxOffsetZ - VisualHitboxHeight * 0.5f; // +15.4
	constexpr float VisualHitboxMaxZ = VisualHitboxOffsetZ + VisualHitboxHeight * 0.5f; // +72.5

	// P9-Fahrtest-Feedback 9: Sichtmodell = Nutzer-Auto (Mint, CC0 1.0,
	// tools/art/convert_car_user.py aus mint-drivable-low-poly-blue-car.glb,
	// bf_car_user.obj). Der 0,5x-Massstab ist in die OBJ-Geometrie
	// eingebacken (190 x 105,94 x 81,4 cm ueber dem Boden, BBox-Mitte bei
	// (0,0,0)). P12: Laufzeitmassstab BFCarVisualScaleRuntime() aus dem
	// Profil (rl_nah 0,7; custom 1,1 = 209 x 116,6 x 89,5 cm), Unterkante
	// bleibt auf dem Boden, CarVisualHeightScale 1.0.
	// Die Modellmitte liegt bei BFCarVisualCenterZRuntime() cm ueber dem
	// Sim-Ursprung (custom: 27,76; rl_nah: ~14,176, Hitbox-Fit). P9-Fahrtest-Feedback 11: Der Actor-Ursprung liegt auf der
	// Sichtmitte (BFCarVisualOrigin = SimPos + (0,0,27,76) in der
	// Welt-Hochachse, NICHT mit SimRot gedreht), das Sichtmodell ist um
	// seinen Modellursprung (BBox-Mitte) zentriert. Damit rotieren
	// Sichtmodell und Kamera-Orbit in allen 3 Achsen um dieselbe sichtbare
	// Mitte (vorher starr um SimPos, 23,69 uu unter der Modellmitte; ein
	// Actor am Punkt SimPos + Rot*Center liefert dieselben Modellpunkte wie
	// vorher und aendert die Rotation nicht). Hitbox/Debug-Overlays werden
	// gegen die Actor-Rotation auf SimPos zurueckversetzt und bleiben in
	// echten Maessen. BallVisualScale bleibt 1.0. Reine Optik - keine
	// Physikwerte geaendert.
	constexpr float CarVisualScale = 1.1f; // P11-3: Sichtmodell x1,10
	constexpr float BallVisualScale = 1.0f;
	constexpr float CarVisualHeightScale = 1.0f;
	// Sichtbare Fahrzeugmitte des Nutzer-Modells in Modell-Lokal-Koordinaten
	// (cm, BBox-Mitte (0,0,0)); als Versatz relativ zum Sim-Ursprung:
	// CarVisualCenterX = 0, CarVisualCenterY = 0; Laufzeit-Z via
	// BFCarVisualCenterZRuntime() (custom: 27,76 = 40,7 * 1,1 - 17,01;
	// rl_nah: ~14,176 mit Z-Skala des Hitbox-Fits; Unterkante auf dem Boden).
	constexpr float CarVisualCenterX = 0.0f;
	constexpr float CarVisualCenterY = 0.0f;
	constexpr float CarVisualCenterZ = 27.76f;
	// Nutzer-Modell-Dach relativ zur Modellmitte (Z +40,68 cm unskaliert,
	// mit CarVisualScale = 1,1 also +44,75 cm = 72,51 cm ueber dem
	// Sim-Ursprung = 89,52 cm ueber dem Boden) fuer NameTag/
	// DebugBackendText in BFCarActor::CarVisualRoofZ().
	// P12d: Sichtmodell "Stylized Car" (Split Studios, Sketchfab Free Standard),
	// gebacken auf 180 x 118 x 81,4 cm bei CarVisualScale 1,0 -> bei rl_nah
	// (x0,7) 126 x 82,6 x 57,0 cm und damit passend zur Octane-Hitbox
	// (120,507 x 86,699 x 38,659; Oberkante 57,1 ueber Boden).
	// P12e: einheitlicher Massstab (nicht gestaucht): x1,0 = 190 x 97,2 x 74,5 cm;
	// bei rl_nah (x0,7) 133 x 68,0 x 52,2 cm; Oberkante x1,0 bei +33,81.
	constexpr float CarUserRoofZ = 33.81f;
	// Sicht-Raeder (Achse entlang Y): Mitten in Modell-Lokal-Koordinaten
	// (cm, aus dem GLB, rund mit einheitlichem Massstab 215,93 skaliert).
	// Nur Sichtmodell/Raddrehung - die Physik-/Debug-Raeder bleiben Octane.
	constexpr float CarUserWheelRadius = 16.38f;
	constexpr float CarUserWheelFrontX = 58.24f;
	constexpr float CarUserWheelFrontY = 37.11f;
	constexpr float CarUserWheelRearX = -51.52f;
	constexpr float CarUserWheelRearY = 37.11f;
	constexpr float CarUserWheelCenterZ = -24.32f;
	constexpr float CarUserWheelWidth = 19.73f;

	// P12g/P12h/P12i: Formnahe, einfache Hitbox-Huelle fuer rl_nah
	// (Hitbox-Modus 2, Standard): Seitenprofil (X/Z) in Sim-Lokal-Koordinaten
	// (X vorn, Z hoch, Grundlage SimPos = 17,01 ueber Boden) mit halber Breite
	// je Punkt. RocketSim baut daraus eine btConvexHullShape (Punkte
	// links/rechts gespiegelt, 2 * ShapeHullPointCount). P12h nach
	// Nutzerzeichnung (Seiten-Silhouette, einfach): flaches, immer
	// waagerechtes Dach auf Z 35,1 von der Heckkante bis zur Dachvorderkante,
	// gerade Frontschraege von der Nase zum Dach, senkrechtes Heck,
	// waagerechter Unterboden auf Z 1,4 (= 18,4 uu ueber Boden, gleiche Hoehe
	// wie die Octane-Hitbox-Unterkante). P12i: Unterboden von -12,5 auf 1,4
	// angehoben, weil die zu tiefe Huelle an Wandfuss-Rundungen/Ecken und am
	// Tor haengen blieb. 5 Profilpunkte: Heck unten -> Heck oben -> Dach vorn
	// -> Nase oben -> Nase unten. Alle Autos (AddOctaneCar) nutzen im Modus 2
	// dieselbe Form. MUSS mit BFRocketSim.cpp (GShapeHullProfile)
	// uebereinstimmen; Test Blechfussball.Adapter.HitboxMode prueft die
	// Gleichheit.
	struct FBFHitboxHullPoint { float X; float Z; float HalfY; };
	constexpr int32 ShapeHullPointCount = 5;
	inline void BFGetShapeHullProfile(FBFHitboxHullPoint Out[ShapeHullPointCount])
	{
		// Reihenfolge im X/Z-Profil (Hull-Reihenfolge egal, Bullet rechnet sie):
		// Heck unten -> Heck oben -> Dach vorn -> Nase oben -> Nase unten.
		Out[0] = { -52.6f,   1.4f, 34.0f };
		Out[1] = { -52.6f,  35.1f, 27.0f };
		Out[2] = {  22.0f,  35.1f, 19.0f };
		Out[3] = {  80.4f,   5.0f, 33.5f };
		Out[4] = {  80.4f,   1.4f, 34.0f };
	}
	// 3D-Huellpunkte (je Profilpunkt links -HalfY, dann rechts +HalfY).
	constexpr int32 ShapeHullVertexCount = 2 * ShapeHullPointCount;
	inline void BFGetShapeHullVertices(FVector Out[ShapeHullVertexCount])
	{
		FBFHitboxHullPoint P[ShapeHullPointCount];
		BFGetShapeHullProfile(P);
		for (int32 i = 0; i < ShapeHullPointCount; ++i)
		{
			Out[2 * i] = FVector(P[i].X, -P[i].HalfY, P[i].Z);
			Out[2 * i + 1] = FVector(P[i].X, P[i].HalfY, P[i].Z);
		}
	}
	// Debug-Kanten der Huelle: Seitenketten links/rechts (2 x (N-1)) plus
	// Querrippen an jedem Profilpunkt (N).
	constexpr int32 ShapeHullDebugEdgeCount = 3 * ShapeHullPointCount - 2;
	// Diagnose-Bounding-Box der Huelle (RocketSim hitboxSize/hitboxPosOffset;
	// im Modus 2 nicht als Kollisionsbox genutzt, nur GetCarHitbox/Anzeige).
	constexpr float ShapeHullBBoxSizeX = 133.0f;
	constexpr float ShapeHullBBoxSizeY = 68.0f;
	constexpr float ShapeHullBBoxSizeZ = 33.7f;
	constexpr float ShapeHullBBoxOffsetX = 13.9f;
	constexpr float ShapeHullBBoxOffsetY = 0.0f;
	constexpr float ShapeHullBBoxOffsetZ = 18.25f;

	// P12: Sichtmassstab/Sichtmitte aus dem aktiven Profil (rl_nah: pro Achse
	// in die Octane-Hitbox -> CenterZ ~14,176; custom: 1,1 -> CenterZ 27,76). Die compile-time
	// Konstanten CarVisualScale/CarVisualCenterZ bleiben als custom-Referenz.
	// Modell-Unterkante relativ zur Modellmitte (P12e: 74,5 cm hoch bei x1,0:
	// -40,7 .. +33,81, s. CarUserRoofZ).
	constexpr float CarVisualBottomZ = -40.7f;
	inline float BFCarVisualScaleRuntime()
	{
		return GetBFPhysicsProfileData().CarVisualScale;
	}
	// C (Nutzerfeedback: Optik des Autos stimmt nicht mit der Hitbox):
	// rl_nah passt das Sichtmodell pro Achse in die Octane-Hitbox ein:
	// Laenge 120,507 (X -46,378..+74,130, Mitte 13,876), Breite 86,699,
	// Oberkante = Hitbox-Oberkante 57,095 ueber Boden (= OctaneHitboxMaxZ -
	// OctaneFloorZ), Unterkante bleibt auf dem Boden. Modellmasse bei
	// Skalierung 1,0: 190 x 97,2 x 74,51 (Z -40,7..+33,81).
	// custom bleibt beim bisherigen Einheitsmassstab (CarVisualScale 1,1).
	constexpr float CarUserModelLength = 190.0f;
	constexpr float CarUserModelWidth = 97.2f;
	constexpr float CarUserModelHeight = 74.51f;
	inline bool BFCarFitHitboxActive()
	{
		return GetBFPhysicsProfile() == EBFPhysicsProfile::RLNah;
	}
	inline float BFCarVisualScaleXRuntime()
	{
		return BFCarFitHitboxActive() ? (OctaneHitboxLength / CarUserModelLength) : BFCarVisualScaleRuntime();
	}
	inline float BFCarVisualScaleYRuntime()
	{
		return BFCarFitHitboxActive() ? (OctaneHitboxWidth / CarUserModelWidth) : BFCarVisualScaleRuntime();
	}
	inline float BFCarVisualScaleZRuntime()
	{
		return BFCarFitHitboxActive() ? ((OctaneHitboxMaxZ - OctaneFloorZ) / CarUserModelHeight) : BFCarVisualScaleRuntime();
	}
	inline FVector BFCarVisualScaleVectorRuntime()
	{
		return FVector(BFCarVisualScaleXRuntime(), BFCarVisualScaleYRuntime(), BFCarVisualScaleZRuntime());
	}
	inline float BFCarVisualCenterZRuntime()
	{
		return -CarVisualBottomZ * BFCarVisualScaleZRuntime() + OctaneFloorZ;
	}

	// Kamera-Orbitzentrum (P9-Fahrtest-Feedback 9/11): Die Verfolgerkamera
	// orbitiert um die Sichtmitte des Autos = SimPos + (0,0,CenterZRuntime)
	// (dieselbe Mitte, um die das Sichtmodell rotiert; fest in der
	// Welt-Hochachse, nicht mit SimRot gedreht). Reine Kamera-Geometrie
	// (keine Physik-, Hitbox- oder Actor-Aenderung).
	inline FVector BFCameraOrbitCenter(const FVector& CarPos)
	{
		return CarPos + FVector(CarVisualCenterX, CarVisualCenterY, BFCarVisualCenterZRuntime());
	}

	// P9-Fahrtest-Feedback 11: Actor-Ursprung des Sicht-Autos = Sichtmitte
	// (dieselbe Formel wie das Kamera-Orbitzentrum, Laufzeit-CenterZ).
	// SimPos bleibt der
	// Physik-Ursprung; das Sichtmodell dreht sich um seine BBox-Mitte.
	// Modus 0 von -bf.CarPivot (P11-2): unveraendert dieses Verhalten.
	inline FVector BFCarVisualOrigin(const FVector& SimPos)
	{
		return BFCameraOrbitCenter(SimPos);
	}

	// P11-2: lokaler Versatz der Modellmitte (BBox-Mitte) relativ zum
	// Sim-Ursprung: Hitbox-Mitte X (13,876) und Modellmitte Z (27,76).
	// Modus 1 von -bf.CarPivot (Standard): Actor-Ursprung = angezeigte
	// SimPos, Actor-Drehung = angezeigte SimRot; Modell, Raeder, Naben,
	// Flamme, NameTag und Debug-Text tragen diesen Versatz als lokalen
	// Kinder-Versatz (Welt = SimPos + Rot*(CarVisualOffset + V), V =
	// Modell-Lokal relativ zur Modellmitte). Debug-Hitbox/-Raeder stehen
	// ohne Ausgleich direkt an ihren echten Sim-Lokal-Werten.
	constexpr float CarVisualOffsetX = 13.876f;
	constexpr float CarVisualOffsetY = 0.0f;
	constexpr float CarVisualOffsetZ = 27.76f; // custom-Referenz; Laufzeit: BFCarVisualCenterZRuntime()
	inline FVector BFCarVisualOffset()
	{
		return FVector(CarVisualOffsetX, CarVisualOffsetY, BFCarVisualCenterZRuntime());
	}
	// Actor-Ursprung fuer die Anzeige: Modus 1 -> SimPos, Modus 0 ->
	// Sichtmitte in Welt-Hochachse (BFCarVisualOrigin).
	inline FVector BFCarActorOrigin(const FVector& SimPos, bool bNewPivot)
	{
		return bNewPivot ? SimPos : BFCarVisualOrigin(SimPos);
	}
	// Weltpunkt eines Modell-Lokal-Punkts V (relativ zur Modellmitte).
	inline FVector BFCarVisualWorldPoint(const FVector& SimPos, const FQuat& Rot, const FVector& ModelLocal, bool bNewPivot)
	{
		return bNewPivot
			? SimPos + Rot.RotateVector(BFCarVisualOffset() + ModelLocal)
			: BFCarVisualOrigin(SimPos) + Rot.RotateVector(ModelLocal);
	}
	// Weltpunkt eines Sim-Lokal-Punkts S (z. B. Hitbox-Ecken, Debug-Raeder):
	// in beiden Modi SimPos + Rot*S, ohne Ausgleich.
	inline FVector BFCarSimWorldPoint(const FVector& SimPos, const FQuat& Rot, const FVector& SimLocal)
	{
		return SimPos + Rot.RotateVector(SimLocal);
	}

	// Boost-Pads (boost_pads.gd)
	constexpr float PadSmallAmount = 12.f;
	constexpr float PadBigAmount = 100.f;
	constexpr float PadSmallRespawn = 4.f;
	constexpr float PadBigRespawn = 10.f;
	constexpr float PadSmallRadius = 144.f;
	constexpr float PadBigRadius = 208.f;
	constexpr float PadSmallHeight = 165.f;
	constexpr float PadBigHeight = 168.f;
	// Darstellungsgroesse der Pads (Godot-Referenz/RL-Optik: klein 0,62 m, gross 1,10 m Radius)
	// Pickup-Radien oben bleiben unveraendert (RLBot-Werte).
	constexpr float PadSmallVisualRadius = 62.f;
	constexpr float PadBigVisualRadius = 110.f;
	// Gemeinsame Quelle fuer alle 34 Boost-Pads (P11-6, Reihenfolge:
	// 6 grosse zuerst, dann 28 kleine - wie BFSim::Setup bisher).
	// Positionen = Basiswerte (boost_pads.gd) mal ArenaHorizontalScale,
	// in BF-Koordinaten (X = Laenge, Y = Breite, Z = 0). Die
	// RocketSim-Custom-Pads in BFRocketSim.cpp spiegeln dieselben
	// Basiswerte (anderes Modul, kein BFConfig-Zugriff) und werden in
	// Match.PadsAssignment gegen diese Quelle abgeglichen.
	struct FBoostPadDef
	{
		float X;
		float Y;
		bool Big;
	};
	constexpr int32 BoostPadCount = 34;
	constexpr FBoostPadDef BoostPadDefs[BoostPadCount] = {
		{-4096.f * ArenaHorizontalScale, -3072.f * ArenaHorizontalScale, true},
		{-4096.f * ArenaHorizontalScale, 3072.f * ArenaHorizontalScale, true},
		{0.f, -3584.f * ArenaHorizontalScale, true},
		{0.f, 3584.f * ArenaHorizontalScale, true},
		{4096.f * ArenaHorizontalScale, -3072.f * ArenaHorizontalScale, true},
		{4096.f * ArenaHorizontalScale, 3072.f * ArenaHorizontalScale, true},
		{-4240.f * ArenaHorizontalScale, 0.f, false},
		{-4184.f * ArenaHorizontalScale, -1792.f * ArenaHorizontalScale, false},
		{-4184.f * ArenaHorizontalScale, 1792.f * ArenaHorizontalScale, false},
		{-3308.f * ArenaHorizontalScale, -940.f * ArenaHorizontalScale, false},
		{-3308.f * ArenaHorizontalScale, 940.f * ArenaHorizontalScale, false},
		{-2816.f * ArenaHorizontalScale, 0.f, false},
		{-2484.f * ArenaHorizontalScale, -3584.f * ArenaHorizontalScale, false},
		{-2484.f * ArenaHorizontalScale, 3584.f * ArenaHorizontalScale, false},
		{-2300.f * ArenaHorizontalScale, -1788.f * ArenaHorizontalScale, false},
		{-2300.f * ArenaHorizontalScale, 1788.f * ArenaHorizontalScale, false},
		{-1036.f * ArenaHorizontalScale, -2048.f * ArenaHorizontalScale, false},
		{-1036.f * ArenaHorizontalScale, 2048.f * ArenaHorizontalScale, false},
		{-1024.f * ArenaHorizontalScale, 0.f, false},
		{0.f, -1024.f * ArenaHorizontalScale, false},
		{0.f, 1024.f * ArenaHorizontalScale, false},
		{1024.f * ArenaHorizontalScale, 0.f, false},
		{1036.f * ArenaHorizontalScale, -2048.f * ArenaHorizontalScale, false},
		{1036.f * ArenaHorizontalScale, 2048.f * ArenaHorizontalScale, false},
		{2300.f * ArenaHorizontalScale, -1788.f * ArenaHorizontalScale, false},
		{2300.f * ArenaHorizontalScale, 1788.f * ArenaHorizontalScale, false},
		{2484.f * ArenaHorizontalScale, -3584.f * ArenaHorizontalScale, false},
		{2484.f * ArenaHorizontalScale, 3584.f * ArenaHorizontalScale, false},
		{2816.f * ArenaHorizontalScale, 0.f, false},
		{3308.f * ArenaHorizontalScale, -940.f * ArenaHorizontalScale, false},
		{3308.f * ArenaHorizontalScale, 940.f * ArenaHorizontalScale, false},
		{4184.f * ArenaHorizontalScale, -1792.f * ArenaHorizontalScale, false},
		{4184.f * ArenaHorizontalScale, 1792.f * ArenaHorizontalScale, false},
		{4240.f * ArenaHorizontalScale, 0.f, false}
	};

	// Kickoff-Tabelle (P11-6, gemeinsame Quelle fuer FBFSim::KickoffPosition):
	// Basiswerte aus game_sim.gd kickoff_table, alle horizontal mit
	// ArenaHorizontalScale skaliert. Table[TeamSize][SlotInTeam][2]:
	// [0] = Godot Z (BF Y, Laengsversatz), [1] = Godot X (BF X, Breitenausdehnung).
	// Die zweite Haelfte (Slot >= TeamSize) spiegelt beide Koordinaten.
	inline void KickoffPosition(int32 TeamSize, int32 Slot, FVector& OutPos, float& OutYawDeg)
	{
		static const float Table[5][4][2] = {
			{{0.f,0.f},{0.f,0.f},{0.f,0.f},{0.f,0.f}},
			{{0.f,-4608.f},{0.f,0.f},{0.f,0.f},{0.f,0.f}},
			{{-2048.f,-2560.f},{256.f,-3840.f},{0.f,0.f},{0.f,0.f}},
			{{-2048.f,-2560.f},{-256.f,-3840.f},{256.f,-3840.f},{0.f,0.f}},
			{{-2048.f,-2560.f},{-256.f,-3840.f},{256.f,-3840.f},{0.f,-4608.f}}
		};
		const int32 Clamped = FMath::Clamp(TeamSize, 1, 4);
		const int32 Idx = Slot < Clamped ? Slot : Slot - Clamped;
		const float Lateral = Table[Clamped][Idx][0] * ArenaHorizontalScale;
		const float Length = Table[Clamped][Idx][1] * ArenaHorizontalScale;
		float X = Length, Y = Lateral;
		if (Slot >= Clamped) { X = -X; Y = -Y; }
		OutPos = FVector(X, Y, CarRestOffset);
		FVector Dir = -OutPos; Dir.Z = 0.f;
		if (Dir.SizeSquared() < 1.f) Dir = (Slot < Clamped) ? FVector(1.f,0.f,0.f) : FVector(-1.f,0.f,0.f);
		OutYawDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
	}

	// Match
	constexpr float MatchTime = 300.f;
	constexpr float CountdownTime = 3.f;
	constexpr float GoalPauseTime = 2.5f;
	constexpr float RespawnTime = 3.f;
	constexpr float DemolitionMinApproach = 1000.f;
	constexpr float ReconnectGrace = 30.f;
	constexpr int32 DefaultPort = 7777;
	constexpr float TickRate = 60.f;
	// Anzeige-Interpolation: Spruenge ueber dem Doppelten des schnellsten
	// Sim-Schritts gelten als Teleport (Reset/Kickoff/Respawn).
	constexpr float CarRenderSnapDistance = 2.f * BoostMaxSpeed / TickRate;  // 76,7 uu
	constexpr float BallRenderSnapDistance = 2.f * BallMaxSpeed / TickRate;  // 200 uu
	constexpr int32 ProtocolVersion = 7; // 4: Autowahl (CarModel); 5: Arena Originalmass (P13); 6: Pfostenrundung, Ballwahl des Hosts; 7: Autos 10-13, Hitbox-Klassen
}
