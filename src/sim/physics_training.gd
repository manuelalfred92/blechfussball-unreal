extends "res://src/sim/physics_match.gd"
## Physikbasiertes Training (offline): nutzt Rigid-Body-Fahrzeug und Ball
## aus PhysicsMatch mit denselben Übungen wie TrainingSim:
## - "free":   Freies Training (Ball kehrt nach Tor in die Mitte zurück)
## - "shots":  Schusstraining (Ball an wechselnden Positionen vor dem Tor)
## - "aerial": Flankentraining (hohe Bälle in Tornähe)

var mode := "free"
var goals := 0
var attempts := 0
var streak := 0
var best_streak := 0
var shot_timer := 0.0
var shot_done := false
var respawn_timer := 0.0
var rng := RandomNumberGenerator.new()

var car:
	get:
		return cars[0] if cars.size() > 0 else null


func setup_training(p_mode: String) -> void:
	mode = p_mode if p_mode in ["free", "shots", "aerial"] else "free"
	rng.seed = 424242 + mode.hash()
	goals = 0
	attempts = 0
	streak = 0
	best_streak = 0
	shot_timer = 0.0
	shot_done = false
	respawn_timer = 0.0
	super.setup(1, ["Training"])
	# Zweites Fahrzeug (Slot 1) stilllegen
	var other = cars[1]
	other.freeze = true
	other.active = false
	other.visible = false
	state = Cfg.STATE_PLAYING
	_set_frozen(false)
	other.freeze = true
	_place_car()
	_spawn_ball()


func mode_title() -> String:
	match mode:
		"shots":
			return "SCHUSSTRAINING"
		"aerial":
			return "FLANKENTRAINING"
		_:
			return "FREIES TRAINING"


func _place_car() -> void:
	var c = cars[0]
	c.reset_vehicle(Vector3(-30.0, 0.6, 0.0), Basis(Vector3.UP, -PI * 0.5))
	c.freeze = false
	c.active = true
	c.respawn_timer = 0.0
	c.input = _neutral()


func reset_car() -> void:
	_place_car()


func _spawn_ball() -> void:
	shot_done = false
	shot_timer = 0.0
	respawn_timer = 0.0
	var r := Cfg.BALL_RADIUS
	var p := Vector3(0.0, r + 0.02, 0.0)
	if mode == "shots":
		p = Vector3(rng.randf_range(8.0, 40.0), r + 0.02, rng.randf_range(-20.0, 20.0))
	elif mode == "aerial":
		p = Vector3(rng.randf_range(8.0, 34.0), rng.randf_range(6.0, 11.0), rng.randf_range(-13.0, 13.0))
	ball.global_position = p
	ball.linear_velocity = Vector3.ZERO
	ball.angular_velocity = Vector3.ZERO
	ball.freeze = false


func new_ball() -> void:
	_spawn_ball()


func reset_kickoff() -> void:
	# Wird nur vom Eltern-Setup aufgerufen; Training startet ohne Anstoß.
	pass


func step(dt: float, inputs: Dictionary) -> Array:
	var events: Array = []
	tick += 1
	var c = cars[0]
	c.input = GameSim.sanitize_input(inputs)
	if respawn_timer > 0.0:
		respawn_timer -= dt
		if respawn_timer <= 0.0:
			_spawn_ball()
	# Boost-Pads
	pads.step(dt)
	_pickup_pads(c, events)
	# Ball / Tor / Fehlversuch
	if respawn_timer <= 0.0 and not shot_done:
		shot_timer += dt
		var r := Cfg.BALL_RADIUS
		var hx := Cfg.FIELD_HALF_LENGTH
		var ghw := Cfg.GOAL_HALF_WIDTH
		var gh := Cfg.GOAL_HEIGHT
		var bp: Vector3 = ball.pos
		if bp.x - r > hx and absf(bp.z) < ghw and bp.y < gh:
			shot_done = true
			goals += 1
			if mode != "free":
				attempts += 1
				streak += 1
				best_streak = maxi(best_streak, streak)
			last_goal = {"team": Cfg.TEAM_BLUE, "slot": 0, "own_goal": false, "pos": Vector3(hx, bp.y, bp.z)}
			events.append({"type": "goal", "team": Cfg.TEAM_BLUE, "slot": 0, "name": "", "own_goal": false, "pos": last_goal.pos})
			respawn_timer = 1.1
		elif bp.x + r < -hx and absf(bp.z) < ghw and bp.y < gh:
			shot_done = true
			if mode != "free":
				attempts += 1
				streak = 0
			respawn_timer = 0.7
			events.append({"type": "miss"})
		elif mode != "free":
			var rest: bool = bp.y <= r + 0.12 and ball.vel.length() < 1.2
			var missed := false
			if mode == "shots":
				missed = shot_timer > 12.0 or (shot_timer > 2.5 and rest)
			else:
				missed = shot_timer > 14.0 or (shot_timer > 3.0 and rest)
			if missed:
				shot_done = true
				attempts += 1
				streak = 0
				respawn_timer = 0.7
				events.append({"type": "miss"})
	return events


func _pickup_pads(c, events: Array) -> void:
	for pad in pads.pads:
		if not pad.active:
			continue
		var radius: float = Cfg.PAD_BIG_RADIUS if pad.big else Cfg.PAD_SMALL_RADIUS
		var height: float = Cfg.PAD_BIG_HEIGHT if pad.big else Cfg.PAD_SMALL_HEIGHT
		if c.pos.y > height or c.boost >= Cfg.BOOST_MAX:
			continue
		var dx: float = c.pos.x - pad.pos.x
		var dz: float = c.pos.z - pad.pos.z
		if dx * dx + dz * dz <= radius * radius:
			var amount := Cfg.PAD_BIG_AMOUNT if pad.big else Cfg.PAD_SMALL_AMOUNT
			c.boost = minf(Cfg.BOOST_MAX, c.boost + amount)
			pad.active = false
			pad.timer = Cfg.PAD_BIG_RESPAWN if pad.big else Cfg.PAD_SMALL_RESPAWN
			events.append({"type": "pickup", "slot": 0, "big": pad.big, "pos": pad.pos})
			break
