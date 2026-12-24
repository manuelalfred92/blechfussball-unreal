extends RefCounted
## Autoritative Match-Simulation (läuft ausschließlich auf dem Host).
## Enthält Fahrzeuge, Ball, Boost-Pads, Spielstand, Uhr, Verlängerung und
## Torentscheidung. Alle Zustände sind reine Daten und damit testbar.

const Cfg = preload("res://src/config.gd")
const CarSim = preload("res://src/sim/car_sim.gd")
const BallSim = preload("res://src/sim/ball_sim.gd")
const BoostPads = preload("res://src/sim/boost_pads.gd")

var team_size := 1
var state := Cfg.STATE_COUNTDOWN
var time_left := Cfg.MATCH_TIME
var overtime := false
var countdown := Cfg.COUNTDOWN_TIME
var goal_pause := 0.0
var time_expired := false
var goal_pending_end := false
var score: Array = [0, 0]
var cars: Array = []
var ball: BallSim
var pads: BoostPads
var names: Array = []
var stats: Array = []
var last_goal: Dictionary = {}
var winner := -1
var tick := 0
var goal_scored := false
var last_touch_slot := -1
var last_touch_team := -1


static func sanitize_input(inp: Dictionary) -> Dictionary:
	return {
		"throttle": clampf(float(inp.get("throttle", 0.0)), -1.0, 1.0),
		"steer": clampf(float(inp.get("steer", 0.0)), -1.0, 1.0),
		"jump": bool(inp.get("jump", false)),
		"boost": bool(inp.get("boost", false)),
		"drift": bool(inp.get("drift", false)),
		"air_roll": clampf(float(inp.get("air_roll", 0.0)), -1.0, 1.0),
	}


func setup(p_team_size: int, slot_names: Array) -> void:
	team_size = p_team_size
	names = slot_names.duplicate()
	cars.clear()
	stats.clear()
	for slot in range(team_size * 2):
		var car := CarSim.new()
		car.slot = slot
		car.team = team_of(slot)
		cars.append(car)
		stats.append({"goals": 0, "shots": 0, "saves": 0})
	ball = BallSim.new()
	pads = BoostPads.new()
	reset_kickoff()


func team_of(slot: int) -> int:
	return Cfg.TEAM_BLUE if slot < team_size else Cfg.TEAM_ORANGE


func player_count() -> int:
	return team_size * 2


func start() -> void:
	score = [0, 0]
	for i in range(stats.size()):
		stats[i] = {"goals": 0, "shots": 0, "saves": 0}
	overtime = false
	time_expired = false
	goal_pending_end = false
	winner = -1
	last_goal = {}
	last_touch_slot = -1
	last_touch_team = -1
	time_left = Cfg.MATCH_TIME
	tick = 0
	reset_kickoff()
	state = Cfg.STATE_COUNTDOWN
	countdown = Cfg.COUNTDOWN_TIME


static func kickoff_table(ts: int) -> Array:
	# Dokumentierte RL-Anstoßpunkte (RLBot Wiki / RLGym), Blau:
	# [x_rl lateral, y_rl Länge, yaw_rl] in uu bzw. rad
	var table := {
		1: [[0.0, -4608.0, PI * 0.5]],
		2: [[-2048.0, -2560.0, PI * 0.25], [256.0, -3840.0, PI * 0.5]],
		3: [[-2048.0, -2560.0, PI * 0.25], [-256.0, -3840.0, PI * 0.5], [256.0, -3840.0, PI * 0.5]],
		4: [[-2048.0, -2560.0, PI * 0.25], [-256.0, -3840.0, PI * 0.5], [256.0, -3840.0, PI * 0.5], [0.0, -4608.0, PI * 0.5]],
	}
	return table.get(ts, table[1])


static func kickoff_transform(ts: int, slot: int) -> Dictionary:
	## Symmetrische Anstoßposition und Blickrichtung für einen Slot.
	## Umrechnung RL → Spiel: X = y_rl/100, Z = x_rl/100, yaw = π/2 − yaw_rl (+π für Orange).
	var base: Array = kickoff_table(ts)
	var idx := slot if slot < ts else slot - ts
	var e: Array = base[idx]
	var x_rl: float = float(e[0]) / 100.0
	var y_rl: float = float(e[1]) / 100.0
	var yaw_rl: float = float(e[2])
	var x := y_rl
	var z := x_rl
	var yaw := PI * 0.5 - yaw_rl
	if slot >= ts:
		x = -x
		z = -z
		yaw += PI
	return {"pos": Vector3(x, Cfg.CAR_GROUND_Y, z), "yaw": yaw}


func kickoff_positions() -> Array:
	## Symmetrische Anstoßpositionen pro Teamgröße, aus Sicht von Blau (-X).
	return kickoff_table(team_size)


func reset_kickoff() -> void:
	ball.reset()
	pads.reset_all()
	goal_scored = false
	time_expired = false
	goal_pending_end = false
	last_touch_slot = -1
	last_touch_team = -1
	for slot in range(cars.size()):
		var car: CarSim = cars[slot]
		var kt := kickoff_transform(team_size, slot)
		car.reset(kt.pos, float(kt.yaw))


func _ball_grounded() -> bool:
	return ball.pos.y <= Cfg.BALL_RADIUS + 0.05


func _finish_regular(events: Array) -> void:
	time_expired = false
	if score[0] == score[1]:
		overtime = true
		reset_kickoff()
		state = Cfg.STATE_COUNTDOWN
		countdown = Cfg.COUNTDOWN_TIME
		events.append({"type": "overtime"})
	else:
		_end_by_score(events)


func _end_by_score(events: Array) -> void:
	winner = Cfg.TEAM_BLUE if score[0] > score[1] else Cfg.TEAM_ORANGE
	state = Cfg.STATE_ENDED
	events.append({"type": "end", "winner": winner})


func step(dt: float, inputs: Dictionary) -> Array:
	var events: Array = []
	tick += 1
	if state == Cfg.STATE_COUNTDOWN:
		countdown -= dt
		if countdown <= 0.0:
			countdown = 0.0
			state = Cfg.STATE_PLAYING
			events.append({"type": "go"})
	elif state == Cfg.STATE_PLAYING:
		if not overtime:
			time_left -= dt
			if time_left <= 0.0:
				time_left = 0.0
				if _ball_grounded():
					_finish_regular(events)
				else:
					time_expired = true
		if state == Cfg.STATE_PLAYING and time_expired and _ball_grounded():
			_finish_regular(events)
		if state == Cfg.STATE_PLAYING:
			_step_cars(dt, inputs, events)
			_car_car_collisions(events)
			ball.step(dt, events)
			_car_ball_collisions(events)
			pads.step(dt)
			_pad_pickups(events)
			_check_goal(events)
	elif state == Cfg.STATE_GOAL_PAUSE:
		goal_pause -= dt
		ball.step(dt, [])
		if goal_pause <= 0.0:
			goal_pause = 0.0
			if goal_pending_end:
				goal_pending_end = false
				_end_by_score(events)
			else:
				reset_kickoff()
				state = Cfg.STATE_COUNTDOWN
				countdown = Cfg.COUNTDOWN_TIME
	elif state == Cfg.STATE_ENDED:
		pass
	return events


func _step_cars(dt: float, inputs: Dictionary, events: Array) -> void:
	for i in range(cars.size()):
		var car: CarSim = cars[i]
		if not car.active:
			continue
		if car.respawn_timer > 0.0:
			car.respawn_timer -= dt
			if car.respawn_timer <= 0.0:
				car.respawn_timer = 0.0
				_respawn_car(car)
				events.append({"type": "respawn", "slot": i, "pos": car.pos})
			continue
		var inp: Dictionary = inputs.get(i, {})
		car.step(dt, inp, events)
		_clamp_car(car)


func _respawn_car(car: CarSim) -> void:
	var x := -30.0 if car.team == Cfg.TEAM_BLUE else 30.0
	car.pos = Vector3(x, Cfg.CAR_GROUND_Y, 0.0)
	car.vel = Vector3.ZERO
	car.yaw = 0.0 if car.team == Cfg.TEAM_BLUE else PI
	car.on_ground = true
	car.boost = Cfg.BOOST_START
	car.boosting = false
	car.supersonic = false
	car.prev_jump = false
	car.can_double_jump = true
	car.flip_timer = 0.0
	car.pitch = 0.0
	car.roll = 0.0


func _clamp_car(car: CarSim) -> void:
	var mx := Cfg.FIELD_HALF_LENGTH - Cfg.CAR_FIELD_MARGIN
	var mz := Cfg.FIELD_HALF_WIDTH - Cfg.CAR_FIELD_MARGIN
	if car.pos.x > mx:
		car.pos.x = mx
		if car.vel.x > 0.0:
			car.vel.x = -car.vel.x * Cfg.CAR_BOUNCE_RESTITUTION
	elif car.pos.x < -mx:
		car.pos.x = -mx
		if car.vel.x < 0.0:
			car.vel.x = -car.vel.x * Cfg.CAR_BOUNCE_RESTITUTION
	if car.pos.z > mz:
		car.pos.z = mz
		if car.vel.z > 0.0:
			car.vel.z = -car.vel.z * Cfg.CAR_BOUNCE_RESTITUTION
	elif car.pos.z < -mz:
		car.pos.z = -mz
		if car.vel.z < 0.0:
			car.vel.z = -car.vel.z * Cfg.CAR_BOUNCE_RESTITUTION


func _car_car_collisions(events: Array) -> void:
	var min_dist := Cfg.CAR_COLLISION_RADIUS * 2.0
	for i in range(cars.size()):
		var a: CarSim = cars[i]
		if not a.active or a.respawn_timer > 0.0:
			continue
		for j in range(i + 1, cars.size()):
			var b: CarSim = cars[j]
			if not b.active or b.respawn_timer > 0.0:
				continue
			var d: Vector3 = b.pos - a.pos
			var dist := d.length()
			if dist >= min_dist or dist < 0.0001:
				continue
			var n := d / dist
			var pen := min_dist - dist
			a.pos -= n * pen * 0.5
			b.pos += n * pen * 0.5
			var rel := a.vel - b.vel
			var approach := rel.dot(n)
			# Demolition: Überschall-Fahrzeug trifft Gegner
			if a.team != b.team:
				if a.supersonic and approach > 10.0:
					_demolish(j, i, events)
					continue
				if b.supersonic and -approach > 10.0:
					_demolish(i, j, events)
					continue
			if approach > 0.0:
				var imp := (1.0 + 0.3) * approach * 0.5
				a.vel -= n * imp
				b.vel += n * imp
				if approach > 12.0:
					events.append({"type": "car_hit", "pos": (a.pos + b.pos) * 0.5, "strength": approach})


func _demolish(victim_slot: int, attacker_slot: int, events: Array) -> void:
	var victim: CarSim = cars[victim_slot]
	victim.respawn_timer = Cfg.RESPAWN_TIME
	victim.vel = Vector3.ZERO
	victim.boosting = false
	victim.supersonic = false
	victim.prev_jump = false
	events.append({
		"type": "demolition",
		"attacker": attacker_slot,
		"victim": victim_slot,
		"pos": victim.pos,
	})


func _car_ball_collisions(events: Array) -> void:
	var r_sum := Cfg.CAR_COLLISION_RADIUS + Cfg.BALL_RADIUS
	for i in range(cars.size()):
		var car: CarSim = cars[i]
		if not car.active or car.respawn_timer > 0.0:
			continue
		var d: Vector3 = ball.pos - car.pos
		var dist := d.length()
		if dist >= r_sum or dist <= 0.0001:
			continue
		var n := d / dist
		var pen := r_sum - dist
		ball.pos += n * pen * 0.85
		car.pos -= n * pen * 0.15
		# Flachere Stoßrichtung: normale Schüsse sollen nicht ständig über das Tor gehen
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
			last_touch_slot = i
			last_touch_team = car.team
			events.append({"type": "hit", "slot": i, "pos": ball.pos, "strength": j})
			# Schussstatistik: starker Kontakt in Richtung gegnerisches Tor
			if j > 6.0:
				if car.team == Cfg.TEAM_BLUE and ball.vel.x > 12.0:
					stats[i].shots += 1
				elif car.team == Cfg.TEAM_ORANGE and ball.vel.x < -12.0:
					stats[i].shots += 1


func _pad_pickups(events: Array) -> void:
	var r2 := Cfg.PAD_PICKUP_RADIUS * Cfg.PAD_PICKUP_RADIUS
	for pad in pads.pads:
		if not pad.active:
			continue
		for i in range(cars.size()):
			var car: CarSim = cars[i]
			if not car.active or car.respawn_timer > 0.0:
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
				events.append({"type": "pickup", "slot": i, "big": pad.big, "pos": pad.pos})
				break


func _check_goal(events: Array) -> void:
	if goal_scored:
		return
	var r := Cfg.BALL_RADIUS
	var hx := Cfg.FIELD_HALF_LENGTH
	var ghw := Cfg.GOAL_HALF_WIDTH
	var gh := Cfg.GOAL_HEIGHT
	var scoring_team := -1
	var goal_pos := Vector3.ZERO
	# Orangefarbenes Tor bei +X: Blau trifft
	if ball.pos.x - r > hx and absf(ball.pos.z) < ghw and ball.pos.y < gh:
		scoring_team = Cfg.TEAM_BLUE
		goal_pos = Vector3(hx, ball.pos.y, ball.pos.z)
	# Blaues Tor bei -X: Orange trifft
	elif ball.pos.x + r < -hx and absf(ball.pos.z) < ghw and ball.pos.y < gh:
		scoring_team = Cfg.TEAM_ORANGE
		goal_pos = Vector3(-hx, ball.pos.y, ball.pos.z)
	if scoring_team < 0:
		return

	goal_scored = true
	score[scoring_team] += 1
	var own_goal := false
	var scorer_slot := last_touch_slot
	if scorer_slot >= 0:
		if team_of(scorer_slot) == scoring_team:
			stats[scorer_slot].goals += 1
		else:
			own_goal = true
			stats[scorer_slot]["own_goals"] = int(stats[scorer_slot].get("own_goals", 0)) + 1
	var scorer_name := "Unbekannt"
	if scorer_slot >= 0 and scorer_slot < names.size():
		scorer_name = str(names[scorer_slot])
	last_goal = {
		"team": scoring_team,
		"slot": scorer_slot,
		"name": scorer_name,
		"own_goal": own_goal,
		"pos": goal_pos,
	}
	events.append({
		"type": "goal",
		"team": scoring_team,
		"slot": scorer_slot,
		"name": scorer_name,
		"own_goal": own_goal,
		"pos": goal_pos,
	})
	state = Cfg.STATE_GOAL_PAUSE
	goal_pause = Cfg.GOAL_PAUSE_TIME
	goal_pending_end = overtime or time_expired or time_left <= 0.0


func to_snapshot() -> Dictionary:
	var car_data: Array = []
	for car in cars:
		var flags := 0
		if car.on_ground:
			flags |= 1
		if car.supersonic:
			flags |= 2
		if car.boosting:
			flags |= 4
		if car.active and car.respawn_timer <= 0.0:
			flags |= 8
		car_data.append([
			car.pos.x, car.pos.y, car.pos.z,
			car.vel.x, car.vel.y, car.vel.z,
			car.yaw, car.boost, flags, car.respawn_timer,
			car.pitch, car.roll,
		])
	var pad_data: Array = []
	for pad in pads.pads:
		pad_data.append(1 if pad.active else 0)
	return {
		"t": tick,
		"st": state,
		"tl": time_left,
		"ov": overtime,
		"cd": countdown,
		"gp": goal_pause,
		"sb": score[0],
		"so": score[1],
		"b": [ball.pos.x, ball.pos.y, ball.pos.z, ball.vel.x, ball.vel.y, ball.vel.z],
		"c": car_data,
		"p": pad_data,
		"lg": last_goal,
		"win": winner,
		"te": time_expired,
	}
