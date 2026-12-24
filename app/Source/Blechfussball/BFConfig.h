#pragma once
#include "CoreMinimal.h"

// Zentrale Spielwerte (Unreal: 1 Einheit = 1 cm, Z = Hoch).
// Portiert aus dem Startmaterial (src/config.gd und src/physics/*), die dort
// dokumentierten Rocket-League-Werte in cm/s^2. 1 uu = 1 cm.
namespace BFConfig
{
	// Arena (X = Laenge mit Toren bei +-5120, Y = Breite, Z = Hoehe)
	constexpr float FieldHalfLength = 5120.f;   // 102,4 m
	constexpr float FieldHalfWidth  = 4096.f;   // 81,92 m
	constexpr float FieldHeight     = 2044.f;   // 20,44 m
	constexpr float GoalHalfWidth   = 892.755f; // 17,8551 m
	constexpr float GoalHeight      = 642.775f; // 6,42775 m
	constexpr float GoalDepth       = 880.f;    // 8,8 m
	constexpr float CornerSum      = 8064.f;    // 45-Grad-Ecken |X|+|Y| = 80,64 m

	// Ball
	constexpr float BallRadius      = 91.25f;   // 0,9125 m
	constexpr float BallMass        = 30.f;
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

	// Match
	constexpr float MatchTime = 300.f;
	constexpr float CountdownTime = 3.f;
	constexpr float GoalPauseTime = 2.5f;
	constexpr float RespawnTime = 3.f;
	constexpr float DemolitionMinApproach = 1000.f;
	constexpr float ReconnectGrace = 30.f;
	constexpr int32 DefaultPort = 7777;
	constexpr float TickRate = 60.f;
	constexpr int32 ProtocolVersion = 1;
}
