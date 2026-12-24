extends Node3D
## Physikbasierte Matchsimulation für Host und Offline-Matches:
## RigidBody3D-Fahrzeuge (CarBody) und Ball (BallBody) in einer Arena aus Cfg.
## Liefert Snapshots im selben Format wie GameSim, damit Welt, HUD und Netzwerk
## unverändert weiterarbeiten. Regeln (Countdown, Zeit, Tore, Verlängerung,
## Boost-Pads, Demolition, Respawn) entsprechen GameSim.

const Cfg = preload("res://src/config.gd")
const CarBody = preload("res://src/physics/car_body.gd")
const BallBody = preload("res://src/physics/ball_body.gd")
const BoostPads = preload("res://src/sim/boost_pads.gd")
const GameSim = preload("res://src/sim/game_sim.gd")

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
var ball: BallBody = null
var pads: BoostPads = null
var names: Array = []
var stats: Array = []
var last_goal: Dictionary = {}
var winner := -1
var tick := 0
var goal_scored := false
var last_touch_slot := -1
var last_touch_team := -1
var respawn_timers: Array = []
var shot_cooldowns: Array = []


static func sanitize_input(inp: Dictionary) -> Dictionary:
	return GameSim.sanitize_input(inp)


func team_of(slot: int) -> int:
	return Cfg.TEAM_BLUE if slot < team_size else Cfg.TEAM_ORANGE


func player_count() -> int:
	return team_size * 2


func _neutral() -> Dictionary:
	return {"throttle": 0.0, "steer": 0.0, "jump": false, "boost": false, "drift": false, "air_roll": 0.0}


func setup(p_team_size: int, slot_names: Array) -> void:
	team_size = p_team_size
	names = slot_names.duplicate()
	_build_arena()
	pads = BoostPads.new()
	ball = BallBody.new()
	ball.mass = 30.0
	ball.gravity_scale = 1.0
	ball.linear_damp = 0.03
	ball.angular_damp = 0.1
	ball.collision_layer = 4
	ball.collision_mask = 1 | 2
	var bshape := SphereShape3D.new()
	bshape.radius = Cfg.BALL_RADIUS
	var bcol := CollisionShape3D.new()
	bcol.shape = bshape
	ball.add_child(bcol)
	var bmat := PhysicsMaterial.new()
	bmat.bounce = 0.6
	bmat.friction = 0.3
	ball.physics_material_override = bmat
	ball.visible = false
	add_child(ball)
	cars.clear()
	stats.clear()
	respawn_timers.clear()
	shot_cooldowns.clear()
	for slot in range(team_size * 2):
		var car = CarBody.new()
		car.slot = slot
		car.team = team_of(slot)
		car.visible = false
		add_child(car)
		cars.append(car)
		stats.append({"goals": 0, "shots": 0, "saves": 0})
		respawn_timers.append(0.0)
		shot_cooldowns.append(0.0)
	reset_kickoff()
	state = Cfg.STATE_COUNTDOWN
	countdown = Cfg.COUNTDOWN_TIME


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


# ------------------------------------------------------------------ Arena (Kollision)

func _add_static_box(pos: Vector3, size: Vector3) -> void:
	var body := StaticBody3D.new()
	body.collision_layer = 1
	body.collision_mask = 0
	body.position = pos
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	body.add_child(cs)
	add_child(body)


func _add_static_box_euler(pos: Vector3, size: Vector3, euler: Vector3) -> void:
	var body := StaticBody3D.new()
	body.collision_layer = 1
	body.collision_mask = 0
	body.position = pos
	body.rotation = euler
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	body.add_child(cs)
	add_child(body)


func _add_static_box_rot(pos: Vector3, size: Vector3, rot_y: float) -> void:
	var body := StaticBody3D.new()
	body.collision_layer = 1
	body.collision_mask = 0
	body.position = pos
	body.rotation.y = rot_y
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	body.add_child(cs)
	add_child(body)


func _build_arena() -> void:
	var hl := Cfg.FIELD_HALF_LENGTH
	var hw := Cfg.FIELD_HALF_WIDTH
	var h := Cfg.FIELD_HEIGHT
	var ghw := Cfg.GOAL_HALF_WIDTH
	var gh := Cfg.GOAL_HEIGHT
	var gd := Cfg.GOAL_DEPTH
	# Boden und Decke
	_add_static_box(Vector3(0, -0.25, 0), Vector3(Cfg.FIELD_LENGTH, 0.5, Cfg.FIELD_WIDTH))
	_add_static_box(Vector3(0, h + 0.25, 0), Vector3(Cfg.FIELD_LENGTH, 0.5, Cfg.FIELD_WIDTH))
	# Seitenwände (z = ±hw)
	_add_static_box(Vector3(0, h * 0.5, -(hw + 0.25)), Vector3(Cfg.FIELD_LENGTH, h, 0.5))
	_add_static_box(Vector3(0, h * 0.5, hw + 0.25), Vector3(Cfg.FIELD_LENGTH, h, 0.5))
	# RL-Ecken: 45°-Abschrägungen (|X| + |Z| = 80,64 m)
	var corner_sum := 80.64
	for sx in [-1.0, 1.0]:
		for sz in [-1.0, 1.0]:
			var ax: float = sx * (corner_sum - hw)
			var az: float = sz * (corner_sum - hl)
			var mid_x: float = (ax + sx * hl) * 0.5
			var mid_z: float = (sz * hw + az) * 0.5
			var seg_len: float = Vector2(sx * (hl - absf(ax)), sz * (hw - absf(az))).length()
			var crot: float = atan2(float(sz), float(sx))
			var nx: float = -float(sx) / sqrt(2.0)
			var nz: float = -float(sz) / sqrt(2.0)
			_add_static_box_rot(Vector3(mid_x - nx * 0.25, h * 0.5, mid_z - nz * 0.25), Vector3(seg_len + 0.6, h, 0.5), crot)
	# RL-Wandrampen am Wandfuß (45°, 1,8 m hoch/tief) – Fahrzeuge können daran hochfahren
	var rd := 0.9
	var rt := 0.106
	var rlen := 2.55
	_add_static_box_euler(Vector3(0, rd - rt, (hw - rd) + rt), Vector3(Cfg.FIELD_LENGTH, 0.3, rlen), Vector3(-PI * 0.25, 0, 0))
	_add_static_box_euler(Vector3(0, rd - rt, -((hw - rd) + rt)), Vector3(Cfg.FIELD_LENGTH, 0.3, rlen), Vector3(PI * 0.25, 0, 0))
	# Stirnwände: Rampen links/rechts neben den Toren
	var seg_ramp: float = hw - ghw
	var rz := (hw + ghw) * 0.5
	for sz in [-1.0, 1.0]:
		_add_static_box_euler(Vector3((hl - rd) + rt, rd - rt, float(sz) * rz), Vector3(rlen, 0.3, seg_ramp), Vector3(0, 0, PI * 0.25))
		_add_static_box_euler(Vector3(-((hl - rd) + rt), rd - rt, float(sz) * rz), Vector3(rlen, 0.3, seg_ramp), Vector3(0, 0, -PI * 0.25))
	# Stirnwände (x = ±hl) mit Toröffnung (Breite 2*ghw, Höhe gh)
	for side in [-1.0, 1.0]:
		var x: float = side * (hl + 0.25)
		var seg_w: float = hw - ghw
		# links/rechts neben dem Tor (volle Höhe)
		_add_static_box(Vector3(x, h * 0.5, -(ghw + seg_w * 0.5)), Vector3(0.5, h, seg_w))
		_add_static_box(Vector3(x, h * 0.5, ghw + seg_w * 0.5), Vector3(0.5, h, seg_w))
		# über dem Tor
		var top_h: float = h - gh
		_add_static_box(Vector3(x, gh + top_h * 0.5, 0), Vector3(0.5, top_h, ghw * 2.0))
		# Torraum: Rückwand, Seitenwände, Decke
		_add_static_box(Vector3(side * (hl + gd + 0.25), gh * 0.5, 0), Vector3(0.5, gh, ghw * 2.0 + 1.0))
		_add_static_box(Vector3(side * (hl + gd * 0.5), gh * 0.5, -(ghw + 0.25)), Vector3(gd, gh, 0.5))
		_add_static_box(Vector3(side * (hl + gd * 0.5), gh * 0.5, ghw + 0.25), Vector3(gd, gh, 0.5))
		_add_static_box(Vector3(side * (hl + gd * 0.5), gh + 0.25, 0), Vector3(gd, 0.5, ghw * 2.0))


# ------------------------------------------------------------------ Kickoff / Zustände

func reset_kickoff() -> void:
	pads.reset_all()
	goal_scored = false
	time_expired = false
	goal_pending_end = false
	last_touch_slot = -1
	last_touch_team = -1
	for slot in range(cars.size()):
		var car = cars[slot]
		var kt: Dictionary = GameSim.kickoff_transform(team_size, slot)
		var yaw: float = float(kt.yaw)
		car.reset_vehicle(Vector3(kt.pos.x, 0.6, kt.pos.z), Basis(Vector3.UP, -yaw - PI * 0.5))
		car.freeze = true
		car.active = true
		car.respawn_timer = 0.0
		respawn_timers[slot] = 0.0
		car.input = _neutral()
	ball.global_position = Vector3(0.0, Cfg.BALL_RADIUS + 0.02, 0.0)
	ball.linear_velocity = Vector3.ZERO
	ball.angular_velocity = Vector3.ZERO
	ball.freeze = true


func _set_frozen(frozen: bool) -> void:
	for slot in range(cars.size()):
		var car = cars[slot]
		if respawn_timers[slot] > 0.0:
			car.freeze = true
			continue
		car.freeze = frozen
	ball.freeze = frozen


func _ball_grounded() -> bool:
	return ball.global_position.y <= Cfg.BALL_RADIUS + 0.1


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
	_set_frozen(true)
	events.append({"type": "end", "winner": winner})


# ------------------------------------------------------------------ Tick

func step(dt: float, inputs: Dictionary) -> Array:
	var events: Array = []
	tick += 1
	for slot in range(cars.size()):
		var car = cars[slot]
		if car.just_jumped:
			car.just_jumped = false
			events.append({"type": "jump", "slot": slot, "pos": car.pos, "double": false})
		if state == Cfg.STATE_PLAYING and respawn_timers[slot] <= 0.0:
			car.input = GameSim.sanitize_input(inputs.get(slot, {}))
		else:
			car.input = _neutral()
	if state == Cfg.STATE_COUNTDOWN:
		countdown -= dt
		if countdown <= 0.0:
			countdown = 0.0
			state = Cfg.STATE_PLAYING
			_set_frozen(false)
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
			_step_respawns(dt, events)
			_step_pads(dt, events)
			_step_contacts(dt, events)
			_step_demolition(events)
			_check_goal(events)
	elif state == Cfg.STATE_GOAL_PAUSE:
		goal_pause -= dt
		if goal_pause <= 0.0:
			goal_pause = 0.0
			if goal_pending_end:
				goal_pending_end = false
				_end_by_score(events)
			else:
				reset_kickoff()
				state = Cfg.STATE_COUNTDOWN
				countdown = Cfg.COUNTDOWN_TIME
	return events


func _step_respawns(dt: float, events: Array) -> void:
	for slot in range(cars.size()):
		if respawn_timers[slot] > 0.0:
			respawn_timers[slot] = maxf(0.0, respawn_timers[slot] - dt)
			cars[slot].respawn_timer = respawn_timers[slot]
			if respawn_timers[slot] <= 0.0:
				_respawn_car(slot)
				events.append({"type": "respawn", "slot": slot, "pos": cars[slot].pos})


func _respawn_car(slot: int) -> void:
	var car = cars[slot]
	var x := -30.0 if car.team == Cfg.TEAM_BLUE else 30.0
	var yaw := 0.0 if car.team == Cfg.TEAM_BLUE else PI
	car.reset_vehicle(Vector3(x, 0.6, 0.0), Basis(Vector3.UP, -yaw - PI * 0.5))
	car.freeze = false
	car.active = true
	car.respawn_timer = 0.0
	car.input = _neutral()


func _step_pads(dt: float, events: Array) -> void:
	pads.step(dt)
	for pad in pads.pads:
		if not pad.active:
			continue
		var radius: float = Cfg.PAD_BIG_RADIUS if pad.big else Cfg.PAD_SMALL_RADIUS
		var height: float = Cfg.PAD_BIG_HEIGHT if pad.big else Cfg.PAD_SMALL_HEIGHT
		var r2 := radius * radius
		for slot in range(cars.size()):
			if respawn_timers[slot] > 0.0:
				continue
			var car = cars[slot]
			if car.pos.y > height:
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
				events.append({"type": "pickup", "slot": slot, "big": pad.big, "pos": pad.pos})
				break


func _step_contacts(dt: float, events: Array) -> void:
	for slot in range(cars.size()):
		shot_cooldowns[slot] = maxf(0.0, shot_cooldowns[slot] - dt)
		if respawn_timers[slot] > 0.0:
			continue
		var car = cars[slot]
		var d: float = car.pos.distance_to(ball.pos)
		if d < Cfg.BALL_RADIUS + 1.3:
			last_touch_slot = slot
			last_touch_team = car.team
			if shot_cooldowns[slot] <= 0.0 and car.speed() > 2.0:
				events.append({"type": "hit", "slot": slot, "pos": ball.pos, "strength": car.speed()})
			if shot_cooldowns[slot] <= 0.0 and car.speed() > 6.0:
				var toward: bool = (car.team == Cfg.TEAM_BLUE and ball.vel.x > 8.0) or (car.team == Cfg.TEAM_ORANGE and ball.vel.x < -8.0)
				if toward:
					stats[slot].shots += 1
					shot_cooldowns[slot] = 0.6


func _step_demolition(events: Array) -> void:
	for i in range(cars.size()):
		if respawn_timers[i] > 0.0:
			continue
		for j in range(i + 1, cars.size()):
			if respawn_timers[j] > 0.0:
				continue
			if cars[i].team == cars[j].team:
				continue
			var a = cars[i]
			var b = cars[j]
			var d: Vector3 = b.pos - a.pos
			var dist := d.length()
			if dist > 2.6 or dist < 0.001:
				continue
			var n := d / dist
			var approach: float = (a.vel - b.vel).dot(n)
			if a.supersonic and approach > 10.0:
				_demolish(j, i, events)
			elif b.supersonic and -approach > 10.0:
				_demolish(i, j, events)


func _demolish(victim: int, attacker: int, events: Array) -> void:
	var car = cars[victim]
	respawn_timers[victim] = Cfg.RESPAWN_TIME
	car.respawn_timer = Cfg.RESPAWN_TIME
	car.freeze = true
	car.active = false
	car.linear_velocity = Vector3.ZERO
	car.angular_velocity = Vector3.ZERO
	events.append({"type": "demolition", "attacker": attacker, "victim": victim, "pos": car.pos})


func _check_goal(events: Array) -> void:
	if goal_scored:
		return
	var r := Cfg.BALL_RADIUS
	var hx := Cfg.FIELD_HALF_LENGTH
	var ghw := Cfg.GOAL_HALF_WIDTH
	var gh := Cfg.GOAL_HEIGHT
	var bp: Vector3 = ball.pos
	var scoring_team := -1
	var goal_pos := Vector3.ZERO
	if bp.x - r > hx and absf(bp.z) < ghw and bp.y < gh:
		scoring_team = Cfg.TEAM_BLUE
		goal_pos = Vector3(hx, bp.y, bp.z)
	elif bp.x + r < -hx and absf(bp.z) < ghw and bp.y < gh:
		scoring_team = Cfg.TEAM_ORANGE
		goal_pos = Vector3(-hx, bp.y, bp.z)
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
	last_goal = {"team": scoring_team, "slot": scorer_slot, "name": scorer_name, "own_goal": own_goal, "pos": goal_pos}
	events.append({"type": "goal", "team": scoring_team, "slot": scorer_slot, "name": scorer_name, "own_goal": own_goal, "pos": goal_pos})
	state = Cfg.STATE_GOAL_PAUSE
	goal_pause = Cfg.GOAL_PAUSE_TIME
	goal_pending_end = overtime or time_expired or time_left <= 0.0
	_set_frozen(true)


# ------------------------------------------------------------------ Snapshot

func to_snapshot() -> Dictionary:
	var car_data: Array = []
	for i in range(cars.size()):
		var car = cars[i]
		var flags := 0
		if car.grounded:
			flags |= 1
		if car.supersonic:
			flags |= 2
		if car.boosting:
			flags |= 4
		if respawn_timers[i] <= 0.0:
			flags |= 8
		var p: Vector3 = car.global_position
		var v: Vector3 = car.linear_velocity
		var q: Quaternion = car.global_transform.basis.get_rotation_quaternion()
		car_data.append([
			p.x, p.y, p.z,
			v.x, v.y, v.z,
			car.yaw, car.boost, flags, respawn_timers[i],
			car.pitch_visual, car.roll_visual,
			q.x, q.y, q.z, q.w,
		])
	var pad_data: Array = []
	for pad in pads.pads:
		pad_data.append(1 if pad.active else 0)
	var bp: Vector3 = ball.global_position
	var bv: Vector3 = ball.linear_velocity
	return {
		"t": tick,
		"st": state,
		"tl": time_left,
		"ov": overtime,
		"cd": countdown,
		"gp": goal_pause,
		"sb": score[0],
		"so": score[1],
		"b": [bp.x, bp.y, bp.z, bv.x, bv.y, bv.z],
		"c": car_data,
		"p": pad_data,
		"lg": last_goal,
		"win": winner,
		"te": time_expired,
	}
