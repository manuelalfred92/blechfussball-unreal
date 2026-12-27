#pragma once
#include "../../../BaseInc.h"

RS_NS_START

struct WheelPairConfig {
	// Radius of both wheels
	float wheelRadius;

	// How far out the suspension rests
	float suspensionRestLength;

	// Where the wheel actually connects (suspension start position)
	// NOTE: Y should ALWAYS be positive. It will be automatically negated when creating the second wheel. 
	Vec connectionPointOffset;
};

#define WHEEL_PAIR_CONFIG_SERIALIZATION_FIELDS(name) \
name.connectionPointOffset, name.suspensionRestLength, name.wheelRadius

struct CarConfig {
	// Full size of hitbox (NOT the half-size/extent)
	Vec hitboxSize;

	// Offset of the hitbox (from it's origin)
	// NOTE: Does not effect car's center of mass, that's always at local (0,0,0)
	Vec hitboxPosOffset;

	WheelPairConfig frontWheels, backWheels;

	// Car has three-wheel behavior (psyclops)
	// NOTE: The psyclops actually has 4 wheels, the front two are combined
	// No car actually has only 3 simulated wheels
	bool threeWheels = false;

	// (|yaw| + |pitch| + |roll|) will need to be >= this in order to flip
	float dodgeDeadzone = 0.5f;

	// P12e (Blechfussball): optionale zusaetzliche Compound-Hitbox-Teile
	// (Groesse + Offset in Auto-Lokal-Koordinaten, UU). Standard 0 = nur die
	// Haupt-Hitbox wie bisher.
	static constexpr int MAX_EXTRA_HITBOXES = 7;
	int numExtraHitboxes = 0;
	Vec extraHitboxSizes[MAX_EXTRA_HITBOXES] = {};
	Vec extraHitboxOffsets[MAX_EXTRA_HITBOXES] = {};

	// P12g (Blechfussball): optionale formnahe konvexe Huelle (Modus 2).
	// Ab numHullPoints >= 4 ersetzt eine btConvexHullShape aus diesen
	// Punkten (Auto-Lokal, UU) die Basis-/Extra-Boxen im Compound-Shape.
	static constexpr int MAX_HULL_POINTS = 32;
	int numHullPoints = 0;
	Vec hullPoints[MAX_HULL_POINTS] = {};
};

#define CAR_CONFIG_SERIALIZATION_FIELDS(name) \
name.dodgeDeadzone, name.hitboxPosOffset, name.hitboxSize, \
WHEEL_PAIR_CONFIG_SERIALIZATION_FIELDS(name.frontWheels), \
WHEEL_PAIR_CONFIG_SERIALIZATION_FIELDS(name.backWheels) \

// Global car configurations for all car type presets
// NOTE: CAR_CONFIG_PLANK is the batmobile preset
const extern CarConfig
	CAR_CONFIG_OCTANE, CAR_CONFIG_DOMINUS, CAR_CONFIG_PLANK, CAR_CONFIG_BREAKOUT, CAR_CONFIG_HYBRID, CAR_CONFIG_MERC, CAR_CONFIG_PSYCLOPS;

RS_NS_END