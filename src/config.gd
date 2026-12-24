extends RefCounted
## Zentrale Spielwerte für Blechfussball.
## Alle Werte sind eigene Designwerte (Meter, Sekunden, rad/s) und keine aus
## Rocket League extrahierten Daten.

# --- Arena (X = Längsachse mit Toren bei ±HALF_LENGTH, Y = Höhe, Z = Breite) ---
# Maße nach dokumentierten Rocket-League-Werten (1 uu = 1 cm; RLBot Wiki, RLGym)
const FIELD_LENGTH := 102.4
const FIELD_HALF_LENGTH := 51.2
const FIELD_WIDTH := 81.92
const FIELD_HALF_WIDTH := 40.96
const FIELD_HEIGHT := 20.44
const GOAL_WIDTH := 17.8551
const GOAL_HALF_WIDTH := 8.92755
const GOAL_HEIGHT := 6.42775
const GOAL_DEPTH := 8.8

# --- Ball ---
const BALL_RADIUS := 0.9125
const BALL_MASS := 1.0
const BALL_GRAVITY := 18.0
const BALL_RESTITUTION := 0.72
const BALL_DRAG := 0.02
const BALL_MAX_SPEED := 70.0
const BALL_ROLL_FRICTION := 0.25

# --- Fahrzeug ---
# Sicht- und Logikmaße; die Physik nutzt src/physics/car_body.gd (RL-Hitbox 1,18 × 0,84 × 0,36 m)
const CAR_LENGTH := 1.18
const CAR_WIDTH := 0.84
const CAR_HEIGHT := 0.36
const CAR_GROUND_Y := 0.18
const CAR_COLLISION_RADIUS := 1.15
const CAR_MASS := 3.5
const CAR_MAX_SPEED := 28.0
const CAR_BOOST_MAX_SPEED := 42.0
const CAR_REVERSE_MAX := 14.0
const CAR_ACCEL := 30.0
const CAR_BRAKE := 60.0
const CAR_COAST := 6.0
const CAR_STEER_RATE := 2.6
const CAR_GRIP := 8.0
const CAR_DRIFT_GRIP := 1.2
const CAR_JUMP_IMPULSE := 9.5
const CAR_DOUBLE_JUMP_IMPULSE := 8.5
const CAR_FLIP_IMPULSE := 11.0
const CAR_FLIP_TIME := 0.5
const CAR_AIR_CONTROL := 3.2
const CAR_BOOST_AIR_ACCEL := 20.0
const CAR_GRAVITY := 24.0
const CAR_SUPERSONIC_SPEED := 34.0
const CAR_BOUNCE_RESTITUTION := 0.3
const CAR_BALL_RESTITUTION := 0.65
const CAR_BALL_BOOST_BONUS := 6.0
const CAR_BALL_BASE_PUSH := 2.0
const CAR_FIELD_MARGIN := 1.0

# --- Boost ---
const BOOST_START := 33.0
const BOOST_MAX := 100.0
const BOOST_CONSUME := 33.0
const BOOST_ACCEL := 24.0
const PAD_SMALL_AMOUNT := 12.0
const PAD_BIG_AMOUNT := 100.0
const PAD_SMALL_RESPAWN := 4.0
const PAD_BIG_RESPAWN := 10.0
const PAD_PICKUP_RADIUS := 1.8
const PAD_PICKUP_MAX_HEIGHT := 3.0
# RL-Werte (RLBot Wiki): kleine Pads Radius 144 uu / Höhe 165 uu, große 208 uu / 168 uu
const PAD_SMALL_RADIUS := 1.44
const PAD_BIG_RADIUS := 2.08
const PAD_SMALL_HEIGHT := 1.65
const PAD_BIG_HEIGHT := 1.68

# --- Match ---
const MATCH_TIME := 300.0
const COUNTDOWN_TIME := 3.0
const GOAL_PAUSE_TIME := 2.5
const RESPAWN_TIME := 3.0
const DEMOLITION_MIN_SPEED := 34.0
const DEMOLITION_RADIUS := 2.4
const DEMOLITION_DISABLED_TIME := 99999.0

# --- Netzwerk ---
const TICK_RATE := 60.0
const SNAPSHOT_RATE := 30.0
const DEFAULT_PORT := 7777
const MAX_CLIENTS := 7
const RECONNECT_GRACE := 30.0
const PROTOCOL_VERSION := 1

# --- Teams ---
const TEAM_BLUE := 0
const TEAM_ORANGE := 1
const TEAM_NAMES := ["Blau", "Orange"]

const STATE_COUNTDOWN := "countdown"
const STATE_PLAYING := "playing"
const STATE_GOAL_PAUSE := "goal_pause"
const STATE_ENDED := "ended"
