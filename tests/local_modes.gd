extends Node
## Test der lokalen Offline-Modi über die echte Main-Szene:
## Training (Fahrzeug fährt, Ball-Reset) und Match gegen Bots.
## Aufruf: godot --headless --path blechfussball res://tests/local_modes.tscn

const Cfg = preload("res://src/config.gd")

var main: Node
var phase := "training_start"
var elapsed := 0.0
var phase_time := 0.0
var start_x := 0.0
var finished := false


func _ready() -> void:
	var scene: PackedScene = load("res://src/main.tscn")
	main = scene.instantiate()
	add_child(main)
	main._on_training_requested("free")
	phase = "training_run"
	phase_time = 0.0
	Input.action_press("move_forward")


func _physics_process(delta: float) -> void:
	if finished:
		return
	elapsed += delta
	phase_time += delta
	if elapsed > 40.0:
		_fail("Timeout in Phase " + phase)
		return
	match phase:
		"training_run":
			if main.session != "training" or main.training == null or main.world == null:
				_fail("Training wurde nicht gestartet")
				return
			if phase_time > 0.3 and start_x == 0.0:
				start_x = main.training.car.pos.x
			if phase_time > 1.5:
				if main.training.car.pos.x <= start_x + 1.0:
					_fail("Training: Fahrzeug fährt nicht (%.2f -> %.2f)" % [start_x, main.training.car.pos.x])
					return
				if main.hud.training_panel == null or not main.hud.training_panel.visible:
					_fail("Training: HUD-Trainingsanzeige nicht sichtbar")
					return
				# Ball-Reset prüfen
				main.training.ball.pos = Vector3(20.0, 3.0, 5.0)
				main.training.ball.vel = Vector3.ZERO
				main.training.new_ball()
				if main.training.ball.pos.distance_to(Vector3(0.0, Cfg.BALL_RADIUS, 0.0)) > 0.05:
					_fail("Training: Ball-Reset funktioniert nicht")
					return
				Input.action_release("move_forward")
				main._on_leave_game()
				if main.screen != 0:
					_fail("Training: Rückkehr ins Menü fehlgeschlagen")
					return
				main._on_bots_requested(1, 1)
				phase = "bots_run"
				phase_time = 0.0
				start_x = 0.0
				Input.action_press("move_forward")
		"bots_run":
			if main.session != "bots" or main.sim == null or main.bots.size() != 1 or main.world == null:
				_fail("Bots-Match wurde nicht gestartet")
				return
			if phase_time > 0.5 and start_x == 0.0:
				start_x = main.sim.cars[1].pos.x
			if phase_time > 6.0:
				Input.action_release("move_forward")
				if main.sim.state == "countdown":
					_fail("Bots-Match: Countdown endet nicht")
					return
				if absf(main.sim.cars[1].pos.x - start_x) < 1.0:
					_fail("Bots-Match: Bot bewegt sich nicht (%.2f -> %.2f)" % [start_x, main.sim.cars[1].pos.x])
					return
				if not main.hud.visible:
					_fail("Bots-Match: HUD nicht sichtbar")
					return
				_ok("Training und Bots-Match laufen (Bot x %.2f -> %.2f, Zustand %s)" % [start_x, main.sim.cars[1].pos.x, main.sim.state])


func _ok(msg: String) -> void:
	print("LOCAL_OK ", msg)
	finished = true
	phase = "done"
	get_tree().quit(0)


func _fail(msg: String) -> void:
	print("LOCAL_FAIL ", msg)
	finished = true
	phase = "done"
	get_tree().quit(1)
