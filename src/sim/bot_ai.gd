extends RefCounted
## Einfache Bot-Steuerung für Offline-Matches (kein Netzwerk).
## Der Bot erzeugt Eingaben im selben Format wie ein menschlicher Spieler.

const Cfg = preload("res://src/config.gd")

var slot := 0
var team := 0
var difficulty := 1  # 0 = leicht, 1 = normal, 2 = schwer
var rng := RandomNumberGenerator.new()
var decide_timer := 0.0
var target := Vector3.ZERO
var mode := "attack"
var jump_cd := 0.0
var boost_hold := 0.0


func setup(p_slot: int, p_team: int, p_difficulty: int) -> void:
	slot = p_slot
	team = p_team
	difficulty = clampi(p_difficulty, 0, 2)
	rng.seed = 987654321 + p_slot * 7919 + difficulty * 104729
	decide_timer = 0.0
	target = Vector3.ZERO
	mode = "attack"
	jump_cd = 0.0
	boost_hold = 0.0


func think(dt: float, sim, car) -> Dictionary:
	var neutral := {"throttle": 0.0, "steer": 0.0, "jump": false, "boost": false, "drift": false, "air_roll": 0.0}
	if car == null or not car.active or car.respawn_timer > 0.0:
		return neutral
	jump_cd = maxf(0.0, jump_cd - dt)
	boost_hold = maxf(0.0, boost_hold - dt)
	decide_timer -= dt
	if decide_timer <= 0.0:
		decide_timer = [0.35, 0.2, 0.1][difficulty]
		_decide(sim, car)

	var to_target: Vector3 = target - car.pos
	to_target.y = 0.0
	var dist := to_target.length()
	var desired_yaw: float = atan2(to_target.z, to_target.x) if dist > 0.001 else float(car.yaw)
	var ang_err := wrapf(desired_yaw - car.yaw, -PI, PI)
	var steer := clampf(ang_err * 2.2, -1.0, 1.0)
	var throttle := 1.0
	var boost := false
	var jump := false

	# Wenn das Ziel direkt hinter uns liegt und wir langsam sind: rangieren
	if absf(ang_err) > 2.2 and car.speed() < 6.0:
		throttle = -1.0
		steer = -steer
	else:
		throttle = [0.75, 0.9, 1.0][difficulty]
		# Boost nur, wenn grob in Zielrichtung und noch weit weg
		if car.boost > 5.0 and absf(ang_err) < 0.25 and dist > 6.0:
			if boost_hold > 0.0 or rng.randf() < [0.3, 0.7, 1.0][difficulty]:
				boost = true
				boost_hold = 0.25

	# Springen, wenn der Ball hoch über dem Auto ist und wir nahe sind
	var ball = sim.ball
	var bd: Vector3 = ball.pos - car.pos
	var bdist := Vector2(bd.x, bd.z).length()
	if jump_cd <= 0.0 and car.on_ground and bdist < 2.8 and bd.y > 1.6 and bd.y < 6.5:
		jump = true
		jump_cd = [0.9, 0.6, 0.4][difficulty]
	elif jump_cd <= 0.0 and not car.on_ground and car.can_double_jump and bdist < 2.4 and bd.y > 2.0:
		jump = true
		jump_cd = [0.9, 0.6, 0.4][difficulty]

	# Leichte Ungenauigkeit auf niedriger Stufe
	if difficulty == 0 and rng.randf() < 0.03:
		steer = clampf(steer + rng.randf_range(-0.5, 0.5), -1.0, 1.0)

	return {
		"throttle": clampf(throttle, -1.0, 1.0),
		"steer": steer,
		"jump": jump,
		"boost": boost,
		"drift": false,
		"air_roll": 0.0,
	}


func _decide(sim, car) -> void:
	var ball = sim.ball
	var attack_sign := 1.0 if team == Cfg.TEAM_BLUE else -1.0
	var attack_goal := Vector3(Cfg.FIELD_HALF_LENGTH * attack_sign, 1.0, 0.0)
	var own_goal := Vector3(-Cfg.FIELD_HALF_LENGTH * attack_sign, 1.0, 0.0)

	# Nächster Spieler des Teams am Ball greift an, die übrigen decken
	var team_cars: Array = []
	for c in sim.cars:
		if c.team == team and c.active and c.respawn_timer <= 0.0:
			team_cars.append(c)
	team_cars.sort_custom(func(a, b): return a.pos.distance_squared_to(ball.pos) < b.pos.distance_squared_to(ball.pos))
	var is_attacker := false
	if team_cars.size() > 0:
		is_attacker = team_cars[0].slot == car.slot

	if is_attacker:
		mode = "attack"
		var to_goal: Vector3 = attack_goal - ball.pos
		to_goal.y = 0.0
		var dir := to_goal.normalized() if to_goal.length() > 0.01 else Vector3(attack_sign, 0.0, 0.0)
		var behind: Vector3 = ball.pos - dir * 2.4
		behind.y = 0.0
		var on_goal_side: bool = (car.pos - ball.pos).dot(dir) > 0.0
		if on_goal_side and car.pos.distance_to(behind) > 3.5:
			target = Vector3(behind.x, 0.0, behind.z)
		else:
			target = Vector3(ball.pos.x, 0.0, ball.pos.z)
		var noise: float = [1.6, 0.7, 0.25][difficulty]
		target.x += rng.randf_range(-noise, noise)
		target.z += rng.randf_range(-noise, noise)
	else:
		mode = "defend"
		var dist_to_own: float = Vector2(ball.pos.x - own_goal.x, ball.pos.z - own_goal.z).length()
		if dist_to_own < 30.0:
			# Ball in Tornähe: hinter dem Ball aus Sicht des eigenen Tors anfahren
			var away: Vector3 = ball.pos - own_goal
			away.y = 0.0
			var behind2: Vector3 = ball.pos - away.normalized() * 2.4
			target = Vector3(behind2.x, 0.0, behind2.z)
		else:
			# Zwischen eigenem Tor und Ball positionieren
			var goal_to_ball: Vector3 = ball.pos - own_goal
			goal_to_ball.y = 0.0
			var pos := own_goal + goal_to_ball.normalized() * 9.0
			target = Vector3(pos.x, 0.0, pos.z)
		target.x += rng.randf_range(-1.0, 1.0)
		target.z += rng.randf_range(-1.0, 1.0)
