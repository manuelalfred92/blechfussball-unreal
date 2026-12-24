extends Node
## Prüft die physikbasierten Trainingsmodi (Schusstraining, Flankentraining) headless.
## Aufruf: godot --headless --path blechfussball res://tests/training_modes.tscn

const Cfg = preload("res://src/config.gd")
const PhysicsTraining = preload("res://src/sim/physics_training.gd")

var passed := 0
var failed := 0


func check(cond: bool, label: String) -> void:
	if cond:
		passed += 1
	else:
		failed += 1
		print("FAIL: ", label)


func _frames(n: int) -> void:
	for i in range(n):
		await get_tree().physics_frame


func _neutral() -> Dictionary:
	return {"throttle": 0.0, "steer": 0.0, "jump": false, "boost": false, "drift": false, "air_roll": 0.0}


func _ready() -> void:
	call_deferred("_run")


func _run() -> void:
	# --- Schusstraining ---
	var shots = PhysicsTraining.new()
	add_child(shots)
	shots.setup_training("shots")
	await _frames(10)
	check(shots.mode_title() == "SCHUSSTRAINING", "Titel Schusstraining")
	var bp: Vector3 = shots.ball.pos
	check(bp.x >= 8.0 and bp.x <= 40.0 and absf(bp.z) <= 20.0, "Ball startet im Schussbereich (x=%.1f z=%.1f)" % [bp.x, bp.z])
	check(shots.cars.size() == 2 and shots.cars[1].freeze, "Zweites Fahrzeug ist stillgelegt")
	# Tor erzwingen
	shots.ball.global_position = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
	shots.ball.linear_velocity = Vector3(4.0, 0.0, 0.0)
	for i in range(20):
		shots.step(1.0 / 120.0, _neutral())
		await get_tree().physics_frame
	check(shots.goals == 1 and shots.attempts == 1 and shots.streak == 1, "Tor zählt als Versuch und Serie (goals=%d attempts=%d streak=%d)" % [shots.goals, shots.attempts, shots.streak])
	# Neuer Ball nach Respawn
	for i in range(200):
		shots.step(1.0 / 120.0, _neutral())
		await get_tree().physics_frame
	var bp2: Vector3 = shots.ball.pos
	check(bp2.x >= 8.0 and bp2.x <= 40.0, "Neuer Ball nach Tor im Schussbereich (x=%.1f)" % bp2.x)
	# Fehlversuch: Ball liegt still
	shots.ball.global_position = Vector3(10.0, Cfg.BALL_RADIUS + 0.02, 0.0)
	shots.ball.linear_velocity = Vector3.ZERO
	shots.ball.angular_velocity = Vector3.ZERO
	for i in range(420):
		shots.step(1.0 / 120.0, _neutral())
		await get_tree().physics_frame
	check(shots.attempts >= 2 and shots.streak == 0, "Liegender Ball zählt als Fehlversuch (attempts=%d streak=%d)" % [shots.attempts, shots.streak])
	# Fahrzeug bewegt sich mit Gas
	var x0: float = shots.cars[0].pos.x
	for i in range(120):
		shots.step(1.0 / 120.0, {"throttle": 1.0, "steer": 0.0, "jump": false, "boost": false, "drift": false, "air_roll": 0.0})
		await get_tree().physics_frame
	check(absf(shots.cars[0].pos.x - x0) > 1.0, "Fahrzeug fährt im Training (Δx=%.2f)" % absf(shots.cars[0].pos.x - x0))
	shots.queue_free()
	await _frames(5)

	# --- Flankentraining ---
	var aerial = PhysicsTraining.new()
	add_child(aerial)
	aerial.setup_training("aerial")
	await _frames(10)
	check(aerial.mode_title() == "FLANKENTRAINING", "Titel Flankentraining")
	var ap: Vector3 = aerial.ball.pos
	check(ap.y >= 6.0, "Ball startet in der Luft (y=%.2f)" % ap.y)
	aerial.new_ball()
	var ap2: Vector3 = aerial.ball.pos
	check(ap2.y >= 6.0, "Neuer Ball startet wieder in der Luft (y=%.2f)" % ap2.y)
	aerial.queue_free()

	print("")
	print("ERGEBNIS: %d bestanden, %d fehlgeschlagen" % [passed, failed])
	get_tree().quit(0 if failed == 0 else 1)
