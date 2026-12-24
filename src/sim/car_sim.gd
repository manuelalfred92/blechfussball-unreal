extends RefCounted
## Arcade-Fahrzeugphysik. Reine Logik ohne Szenenabhängigkeit, damit sie
## sowohl auf dem Host als auch zur Client-Vorhersage genutzt werden kann.

const Cfg = preload("res://src/config.gd")

var slot := 0
var team := 0
var pos := Vector3.ZERO
var vel := Vector3.ZERO
var yaw := 0.0
var on_ground := true
var boost := Cfg.BOOST_START
var supersonic := false
var boosting := false
var airborne_time := 0.0
var can_double_jump := true
var flip_timer := 0.0
var respawn_timer := 0.0
var prev_jump := false
var pitch := 0.0
var roll := 0.0
var active := true


func reset(p: Vector3, yaw_rad: float) -> void:
	pos = p
	vel = Vector3.ZERO
	yaw = yaw_rad
	on_ground = true
	boost = Cfg.BOOST_START
	supersonic = false
	boosting = false
	airborne_time = 0.0
	can_double_jump = true
	flip_timer = 0.0
	prev_jump = false
	pitch = 0.0
	roll = 0.0


func forward() -> Vector3:
	return Vector3(cos(yaw), 0.0, sin(yaw))


func right_vec() -> Vector3:
	return Vector3(-sin(yaw), 0.0, cos(yaw))


func speed() -> float:
	return vel.length()


func step(dt: float, inp: Dictionary, events: Array) -> void:
	if respawn_timer > 0.0 or not active:
		boosting = false
		return
	var throttle := clampf(float(inp.get("throttle", 0.0)), -1.0, 1.0)
	var steer := clampf(float(inp.get("steer", 0.0)), -1.0, 1.0)
	var jump: bool = bool(inp.get("jump", false))
	var want_boost: bool = bool(inp.get("boost", false))
	var drift: bool = bool(inp.get("drift", false))
	var air_roll := clampf(float(inp.get("air_roll", 0.0)), -1.0, 1.0)
	var jump_pressed := jump and not prev_jump
	prev_jump = jump
	boosting = false

	var fwd := forward()
	var rgt := right_vec()

	if on_ground:
		var vf := vel.dot(fwd)
		var vr := vel.dot(rgt)

		# Lenken: bei niedriger Geschwindigkeit langsamer, beim Rückwärtsfahren umgekehrt
		if absf(steer) > 0.01:
			var speed_factor := clampf(absf(vf) / 8.0, 0.25, 1.0)
			var dir_sign := 1.0 if vf >= -0.5 else -1.0
			yaw += steer * Cfg.CAR_STEER_RATE * speed_factor * dir_sign * dt
			fwd = forward()
			rgt = right_vec()
			vf = vel.dot(fwd)
			vr = vel.dot(rgt)

		# Gas / Bremse / Rückwärts (Boost darf über die normale Höchstgeschwindigkeit hinaus)
		if throttle > 0.01:
			if vf < -0.5:
				vf = move_toward(vf, 0.0, Cfg.CAR_BRAKE * throttle * dt)
			elif vf < Cfg.CAR_MAX_SPEED:
				vf = minf(vf + Cfg.CAR_ACCEL * throttle * dt, Cfg.CAR_MAX_SPEED)
		elif throttle < -0.01:
			if vf > 0.5:
				vf = move_toward(vf, 0.0, Cfg.CAR_BRAKE * (-throttle) * dt)
			else:
				vf = maxf(vf - Cfg.CAR_ACCEL * 0.7 * (-throttle) * dt, -Cfg.CAR_REVERSE_MAX)
		else:
			vf = move_toward(vf, 0.0, Cfg.CAR_COAST * dt)

		# Boost
		if want_boost and boost > 0.0:
			boost = maxf(0.0, boost - Cfg.BOOST_CONSUME * dt)
			boosting = true
			vf = minf(vf + Cfg.BOOST_ACCEL * dt, Cfg.CAR_BOOST_MAX_SPEED)

		# Überhöhte Geschwindigkeit (z. B. nach Flip) langsam abbauen
		var cap := Cfg.CAR_BOOST_MAX_SPEED if boosting else Cfg.CAR_MAX_SPEED
		if vf > cap:
			vf = move_toward(vf, cap, 6.0 * dt)

		# Seitenhaftung (geringer beim Powerslide)
		var grip := Cfg.CAR_DRIFT_GRIP if drift else Cfg.CAR_GRIP
		vr *= exp(-grip * dt)

		vel = fwd * vf + rgt * vr
		vel.y = 0.0

		# Sprung
		if jump_pressed:
			vel.y = Cfg.CAR_JUMP_IMPULSE
			on_ground = false
			airborne_time = 0.0
			can_double_jump = true
			events.append({"type": "jump", "slot": slot, "pos": pos, "double": false})
	else:
		airborne_time += dt

		# Luftsteuerung
		if absf(steer) > 0.01:
			yaw += steer * Cfg.CAR_AIR_CONTROL * dt
		pitch = clampf(pitch - throttle * 2.2 * dt, -0.9, 0.9)
		roll = clampf(roll + air_roll * 4.0 * dt, -1.2, 1.2)

		if jump_pressed:
			if can_double_jump:
				can_double_jump = false
				var dir_f := throttle
				var dir_s := steer
				if absf(dir_f) > 0.2 or absf(dir_s) > 0.2:
					# Gerichteter Flip (Dodge)
					var f2 := forward()
					var r2 := right_vec()
					var d := (f2 * dir_f + r2 * dir_s).normalized()
					vel += d * Cfg.CAR_FLIP_IMPULSE
					vel.y = maxf(vel.y, 2.0)
					flip_timer = Cfg.CAR_FLIP_TIME
					events.append({"type": "jump", "slot": slot, "pos": pos, "double": true, "flip": true})
				else:
					# Doppelsprung
					vel.y = Cfg.CAR_DOUBLE_JUMP_IMPULSE
					events.append({"type": "jump", "slot": slot, "pos": pos, "double": true, "flip": false})

		if want_boost and boost > 0.0:
			boost = maxf(0.0, boost - Cfg.BOOST_CONSUME * dt)
			boosting = true
			vel += forward() * Cfg.CAR_BOOST_AIR_ACCEL * dt
			if vel.length() > Cfg.CAR_BOOST_MAX_SPEED:
				vel = vel.normalized() * Cfg.CAR_BOOST_MAX_SPEED

		vel.y -= Cfg.CAR_GRAVITY * dt
		if flip_timer > 0.0:
			flip_timer = maxf(0.0, flip_timer - dt)

	# Integration
	pos += vel * dt

	# Bodenkontakt
	if pos.y <= Cfg.CAR_GROUND_Y:
		pos.y = Cfg.CAR_GROUND_Y
		if not on_ground and vel.y < -7.0:
			events.append({"type": "land", "slot": slot, "pos": pos})
		on_ground = true
		vel.y = 0.0
		can_double_jump = true
		airborne_time = 0.0
		pitch = 0.0
		roll = 0.0
	else:
		on_ground = false

	supersonic = vel.length() >= Cfg.CAR_SUPERSONIC_SPEED
