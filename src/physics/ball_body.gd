extends RigidBody3D
## Ball mit dokumentierten RL-Grenzwerten (1 uu = 1 cm):
## Maximalgeschwindigkeit 6000 uu/s = 60 m/s, maximale Winkelgeschwindigkeit 6 rad/s.

const MAX_SPEED := 60.0
const MAX_ANGULAR_SPEED := 6.0

var pos: Vector3:
	get:
		return global_position
var vel: Vector3:
	get:
		return linear_velocity


func _physics_process(_dt: float) -> void:
	var sp := linear_velocity.length()
	if sp > MAX_SPEED:
		linear_velocity = linear_velocity / sp * MAX_SPEED
	var av := angular_velocity.length()
	if av > MAX_ANGULAR_SPEED:
		angular_velocity = angular_velocity / av * MAX_ANGULAR_SPEED
