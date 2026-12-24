extends RefCounted
## Kugelphysik des Balls inklusive Arena-, Tor- und Netz-Kollisionen.
## Wird ausschließlich vom Host simuliert.

const Cfg = preload("res://src/config.gd")

var pos := Vector3(0.0, Cfg.BALL_RADIUS, 0.0)
var vel := Vector3.ZERO


func reset() -> void:
	pos = Vector3(0.0, Cfg.BALL_RADIUS, 0.0)
	vel = Vector3.ZERO


func grounded() -> bool:
	return pos.y <= Cfg.BALL_RADIUS + 0.05


func step(dt: float, events: Array) -> void:
	vel.y -= Cfg.BALL_GRAVITY * dt
	vel *= exp(-Cfg.BALL_DRAG * dt)
	pos += vel * dt
	_collide(events)
	# Rollreibung nur am Boden
	if pos.y <= Cfg.BALL_RADIUS + 0.02:
		var f := maxf(0.0, 1.0 - Cfg.BALL_ROLL_FRICTION * dt)
		vel.x *= f
		vel.z *= f
	var sp := vel.length()
	if sp > Cfg.BALL_MAX_SPEED:
		vel = vel / sp * Cfg.BALL_MAX_SPEED


func _bounce_event(events: Array, strength: float) -> void:
	if strength > 3.0:
		events.append({"type": "bounce", "pos": pos, "strength": strength})


func _collide(events: Array) -> void:
	var r := Cfg.BALL_RADIUS
	var hx := Cfg.FIELD_HALF_LENGTH
	var hz := Cfg.FIELD_HALF_WIDTH
	var h := Cfg.FIELD_HEIGHT
	var ghw := Cfg.GOAL_HALF_WIDTH
	var gh := Cfg.GOAL_HEIGHT
	var gd := Cfg.GOAL_DEPTH
	var e := Cfg.BALL_RESTITUTION

	# Boden
	if pos.y - r < 0.0:
		pos.y = r
		if vel.y < 0.0:
			var impact := -vel.y
			vel.y = -vel.y * e
			if absf(vel.y) < 0.8:
				vel.y = 0.0
			_bounce_event(events, impact)

	# Decke
	if pos.y + r > h:
		pos.y = h - r
		if vel.y > 0.0:
			var impact2 := vel.y
			vel.y = -vel.y * e
			_bounce_event(events, impact2)

	# Seitenwände (Z)
	if pos.z - r < -hz:
		pos.z = -hz + r
		if vel.z < 0.0:
			var impact3 := -vel.z
			vel.z = -vel.z * e
			_bounce_event(events, impact3)
	elif pos.z + r > hz:
		pos.z = hz - r
		if vel.z > 0.0:
			var impact4 := vel.z
			vel.z = -vel.z * e
			_bounce_event(events, impact4)

	var in_opening_z := absf(pos.z) <= ghw
	var in_opening_y := pos.y <= gh

	# Endwände (X) mit Toröffnungen
	if pos.x + r > hx:
		if in_opening_z and in_opening_y:
			# Im orangefarbenen Tor (positive X-Seite)
			var back := hx + gd
			if pos.x + r > back:
				pos.x = back - r
				if vel.x > 0.0:
					vel.x = -vel.x * e * 0.6
			if pos.z - r < -ghw:
				pos.z = -ghw + r
				if vel.z < 0.0:
					vel.z = -vel.z * e
			elif pos.z + r > ghw:
				pos.z = ghw - r
				if vel.z > 0.0:
					vel.z = -vel.z * e
			if pos.y + r > gh:
				pos.y = gh - r
				if vel.y > 0.0:
					vel.y = -vel.y * e
		else:
			pos.x = hx - r
			if vel.x > 0.0:
				var impact5 := vel.x
				vel.x = -vel.x * e
				_bounce_event(events, impact5)
	elif pos.x - r < -hx:
		if in_opening_z and in_opening_y:
			# Im blauen Tor (negative X-Seite)
			var back2 := -hx - gd
			if pos.x - r < back2:
				pos.x = back2 + r
				if vel.x < 0.0:
					vel.x = -vel.x * e * 0.6
			if pos.z - r < -ghw:
				pos.z = -ghw + r
				if vel.z < 0.0:
					vel.z = -vel.z * e
			elif pos.z + r > ghw:
				pos.z = ghw - r
				if vel.z > 0.0:
					vel.z = -vel.z * e
			if pos.y + r > gh:
				pos.y = gh - r
				if vel.y > 0.0:
					vel.y = -vel.y * e
		else:
			pos.x = -hx + r
			if vel.x < 0.0:
				var impact6 := -vel.x
				vel.x = -vel.x * e
				_bounce_event(events, impact6)
