extends RefCounted
## Lokale Trainingssimulation (offline, kein Netzwerk):
## - "free":   Freies Training, Ball zurücksetzen mit R
## - "shots":  Schusstraining (Ball an wechselnden Positionen vor dem Tor)
## - "aerial": Flankentraining (hohe Bälle in Tornähe)
## Nutzt dieselbe Fahrzeug-, Ball- und Boost-Pad-Logik wie das Match.

const Cfg = preload("res://src/config.gd")
const CarSim = preload("res://src/sim/car_sim.gd")
const BallSim = preload("res://src/sim/ball_sim.gd")
const BoostPads = preload("res://src/sim/boost_pads.gd")

var mode := "free"
var cars: Array = []
var car: CarSim
var ball: BallSim
var pads: BoostPads
var tick := 0
var goals := 0
var attempts := 0
var streak := 0
var best_streak := 0
var last_goal: Dictionary = {}
var shot_done := false
var respawn_timer := 0.0
var shot_timer := 0.0
var rng := RandomNumberGenerator.new()
var last_touch_slot := -1


func setup(p_mode: String) -> void:
	mode = p_mode if p_mode in ["free", "shots", "aerial"] else "free"
	car = CarSim.new()
	car.slot = 0
	car.team = Cfg.TEAM_BLUE
	car.active = true
	cars = [car]
	ball = BallSim.new()
	pads = BoostPads.new()
	rng.seed = 424242 + mode.hash()
	tick = 0
	goals = 0
	attempts = 0
	streak = 0
	best_streak = 0
	last_goal = {}
	shot_done = false
	respawn_timer = 0.0
	shot_timer = 0.0
	reset_car()
	ball.reset()


func mode_title() -> String:
	match mode:
		"shots":
			return "SCHUSSTRAINING"
		"aerial":
			return "FLANKENTRAINING"
		_:
			return "FREIES TRAINING"


func reset_car() -> void:
	car.reset(Vector3(-30.0, Cfg.CAR_GROUND_Y, 0.0), 0.0)


func new_ball() -> void:
	## R-Taste: Ball sofort neu setzen (freies Training: Mitte, Übungen: neuer Spot).
	if mode == "free":
		ball.reset()
		shot_done = false
		respawn_timer = 0.0
		shot_timer = 0.0
	else:
		_spawn_shot()


func _spawn_shot() -> void:
	shot_done = false
	shot_timer = 0.0
	respawn_timer = 0.0
	if mode == "shots":
		var x := rng.randf_range(6.0, 36.0)
		var z := rng.randf_range(-18.0, 18.0)
		ball.pos = Vector3(x, Cfg.BALL_RADIUS, z)
	else:
		var x2 := rng.randf_range(8.0, 34.0)
		var y2 := rng.randf_range(6.0, 10.5)
		var z2 := rng.randf_range(-13.0, 13.0)
		ball.pos = Vector3(x2, y2, z2)
	ball.vel = Vector3.ZERO


func step(dt: float, inp: Dictionary) -> Array:
	var events: Array = []
	tick += 1
	if respawn_timer > 0.0:
		respawn_timer -= dt
		if respawn_timer <= 0.0:
			respawn_timer = 0.0
			if mode == "free":
				_reset_free_ball()
			else:
				_spawn_shot()

	var cevents: Array = []
	car.step(dt, inp, cevents)
	_clamp_car(car)
	for e in cevents:
		var t := str(e.get("type", ""))
		if t == "jump" or t == "land":
			events.append(e)

	ball.step(dt, events)
	_car_ball_collision(events)
	pads.step(dt)
	_pad_pickups(events)
	_check_goal(events)

	# Fehlschlag-Erkennung in den Übungen
	if mode != "free" and not shot_done and respawn_timer <= 0.0:
		shot_timer += dt
		var missed := false
		if mode == "shots":
			if shot_timer > 12.0:
				missed = true
			elif shot_timer > 2.5 and ball.grounded() and ball.vel.length() < 1.2:
				missed = true
		else:
			if shot_timer > 14.0:
				missed = true
			elif shot_timer > 3.0 and ball.grounded() and ball.vel.length() < 1.2:
				missed = true
		if missed:
			shot_done = true
			attempts += 1
			streak = 0
			respawn_timer = 0.7
			events.append({"type": "miss"})
	return events


func _reset_free_ball() -> void:
	ball.reset()
	shot_done = false
	shot_timer = 0.0


func _clamp_car(c: CarSim) -> void:
	var mx := Cfg.FIELD_HALF_LENGTH - Cfg.CAR_FIELD_MARGIN
	var mz := Cfg.FIELD_HALF_WIDTH - Cfg.CAR_FIELD_MARGIN
	if c.pos.x > mx:
		c.pos.x = mx
		if c.vel.x > 0.0:
			c.vel.x = -c.vel.x * Cfg.CAR_BOUNCE_RESTITUTION
	elif c.pos.x < -mx:
		c.pos.x = -mx
		if c.vel.x < 0.0:
			c.vel.x = -c.vel.x * Cfg.CAR_BOUNCE_RESTITUTION
	if c.pos.z > mz:
		c.pos.z = mz
		if c.vel.z > 0.0:
			c.vel.z = -c.vel.z * Cfg.CAR_BOUNCE_RESTITUTION
	elif c.pos.z < -mz:
		c.pos.z = -mz
		if c.vel.z < 0.0:
			c.vel.z = -c.vel.z * Cfg.CAR_BOUNCE_RESTITUTION


func _car_ball_collision(events: Array) -> void:
	var r_sum := Cfg.CAR_COLLISION_RADIUS + Cfg.BALL_RADIUS
	var d: Vector3 = ball.pos - car.pos
	var dist := d.length()
	if dist >= r_sum or dist <= 0.0001:
		return
	var n := d / dist
	var pen := r_sum - dist
	ball.pos += n * pen * 0.85
	car.pos -= n * pen * 0.15
	var n_imp := Vector3(n.x, n.y * 0.35, n.z).normalized()
	var vrel := ball.vel - car.vel
	var vn := vrel.dot(n_imp)
	if vn < 0.0:
		var inv_mb := 1.0 / Cfg.BALL_MASS
		var inv_mc := 1.0 / Cfg.CAR_MASS
		var j := -(1.0 + Cfg.CAR_BALL_RESTITUTION) * vn / (inv_mb + inv_mc)
		ball.vel += n_imp * (j * inv_mb)
		car.vel -= n_imp * (j * inv_mc) * 0.6
		var bonus := Cfg.CAR_BALL_BASE_PUSH
		if car.boosting:
			bonus += Cfg.CAR_BALL_BOOST_BONUS
		if car.supersonic:
			bonus += Cfg.CAR_BALL_BOOST_BONUS
		ball.vel += n_imp * bonus
		last_touch_slot = 0
		events.append({"type": "hit", "slot": 0, "pos": ball.pos, "strength": j})


func _pad_pickups(events: Array) -> void:
	var r2 := Cfg.PAD_PICKUP_RADIUS * Cfg.PAD_PICKUP_RADIUS
	for pad in pads.pads:
		if not pad.active:
			continue
		if car.pos.y > Cfg.PAD_PICKUP_MAX_HEIGHT:
			continue
		if car.boost >= Cfg.BOOST_MAX:
			continue
		var dx: float = car.pos.x - pad.pos.x
		var dz: float = car.pos.z - pad.pos.z
		if dx * dx + dz * dz <= r2:
			var amount := Cfg.PAD_BIG_AMOUNT if pad.big else Cfg.PAD_SMALL_AMOUNT
			car.boost = minf(Cfg.BOOST_MAX, car.boost + amount)
			pad.active = false
			pad.timer = Cfg.PAD_BIG_RESPAWN if pad.big else Cfg.PAD_SMALL_RESPAWN
			events.append({"type": "pickup", "slot": 0, "big": pad.big, "pos": pad.pos})
			break


func _check_goal(events: Array) -> void:
	if shot_done and mode != "free":
		return
	var r := Cfg.BALL_RADIUS
	var hx := Cfg.FIELD_HALF_LENGTH
	var ghw := Cfg.GOAL_HALF_WIDTH
	var gh := Cfg.GOAL_HEIGHT
	# Angriff auf das orangefarbene Tor (+X)
	if ball.pos.x - r > hx and absf(ball.pos.z) < ghw and ball.pos.y < gh:
		if shot_done:
			return
		shot_done = true
		goals += 1
		if mode != "free":
			attempts += 1
			streak += 1
			best_streak = maxi(best_streak, streak)
		last_goal = {"team": Cfg.TEAM_BLUE, "slot": 0, "own_goal": false, "pos": Vector3(hx, ball.pos.y, ball.pos.z)}
		events.append({"type": "goal", "team": Cfg.TEAM_BLUE, "slot": 0, "name": "", "own_goal": false, "pos": last_goal.pos})
		respawn_timer = 1.1
		return
	# Ball im eigenen Tor (-X): Fehlversuch
	if ball.pos.x + r < -hx and absf(ball.pos.z) < ghw and ball.pos.y < gh:
		if shot_done:
			return
		shot_done = true
		if mode != "free":
			attempts += 1
			streak = 0
		respawn_timer = 0.7
		events.append({"type": "miss"})
