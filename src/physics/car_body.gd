extends RigidBody3D
## Rigid-Body-Fahrzeug mit vier Rad-Raycasts:
## - Feder/Dämpfer pro Rad
## - Reifenreibung (Längs-/Querhaftung, Friction Circle)
## - Gas/Bremse/Rückwärts, Lenkung, Powerslide
## - Boost, Sprung/Doppelsprung/Flip, Luftkontrolle
## - Wand- und Deckenfahren über kontaktbasierte Schwerkraft- und Traktionsachsen
##
## Eingabe: `input` Dictionary mit throttle, steer, jump, boost, drift, air_roll
## (Werte −1..1 bzw. bool). Wird von lab.gd bzw. Tests gesetzt.

# --- Dokumentierte Rocket-League-Werte (1 uu = 1 cm) ---
# Quellen: RLBot Wiki "Useful game values", RLGym common_values.py, RocketSim RLConst.h, rl.source.gs
const LENGTH := 1.18              # Octane-Hitbox: 118 uu lang
const WIDTH := 0.84               # 84 uu breit
const HEIGHT := 0.36              # 36 uu hoch
const WHEEL_RADIUS := 0.30
const SUSPENSION_MAX := 0.45
const SUSPENSION_K := 1600.0
const SUSPENSION_DAMP := 520.0
const VEHICLE_MASS := 180.0       # RL: 180
const ENGINE_ACCEL_0 := 16.0      # RL: 1600 uu/s² bei v = 0
const ENGINE_ACCEL_14 := 1.6      # RL: 160 uu/s² bei v = 1400 uu/s
const ENGINE_SPEED_FULL := 14.0   # RL: 1400 uu/s
const MAX_SPEED := 14.1           # RL: 1410 uu/s (Gas ohne Boost)
const BOOST_MAX_SPEED := 23.0     # RL: 2300 uu/s
const SUPERSONIC_SPEED := 22.0    # RL: 2200 uu/s
const BRAKE_ACCEL := 35.0         # RL: 3500 uu/s²
const COAST_DECEL := 5.25         # RL: 525 uu/s²
const REVERSE_MAX := 14.1
const MAX_STEER := 0.55
const STEER_SPEED_FALLOFF := 0.045
const GRIP_LAT := 250.0
const GRIP_DRIFT := 40.0
const FRICTION_MU := 3.0
const FRICTION_MU_DRIFT := 0.6
const GRAVITY := 6.5              # RL: 650 uu/s²
const JUMP_IMPULSE := 2.91667     # RL: 291,667 uu/s
const JUMP_HOLD_ACCEL := 14.58333 # RL: 1458,333 uu/s² (max. 0,2 s)
const JUMP_HOLD_TIME := 0.2       # RL: 0,2 s
const DOUBLE_JUMP_IMPULSE := 2.91667
const DOUBLE_JUMP_MAX_DELAY := 1.25  # RL: 1,25 s
const FLIP_IMPULSE := 5.0         # RL: 90000/180 = 500 uu/s
const FLIP_IMPULSE_BACK := 5.33333
const FLIP_TIME := 0.65          # RL: dodge torque time
const FLIP_RATE := TAU / FLIP_TIME
const AIR_TORQUE_PITCH := 156.0   # RL: 12,46 rad/s² (Trägheit ~12,5 kg·m²)
const AIR_TORQUE_YAW := 287.0     # RL: 9,11 rad/s² (Trägheit ~31,5 kg·m²)
const AIR_TORQUE_ROLL := 875.0    # RL: 38,34 rad/s² (Trägheit ~22,8 kg·m²)
const MAX_ANG_SPEED := 5.5        # RL: 5,5 rad/s
const BOOST_ACCEL := 9.91666      # RL: 991,666 uu/s² (Boden)
const BOOST_ACCEL_AIR := 10.58333 # RL: 1058,333 uu/s² (Luft)
const BOOST_CONSUME := 33.3       # RL: 33,3/s
const BOOST_MAX := 100.0
const BOOST_START := 33.3         # RL: 33,3
const CONTACT_MEMORY := 0.15

var input := {"throttle": 0.0, "steer": 0.0, "jump": false, "boost": false, "drift": false, "air_roll": 0.0}
var boost := BOOST_START
var can_double_jump := true
var grounded := false
var last_contact_time := -10.0
var contact_normal := Vector3.UP
var pitch_visual := 0.0
var roll_visual := 0.0
var supersonic := false
var ball_ref: RigidBody3D = null
var boosting := false
var just_jumped := false

# --- Kompatibilität mit der Spiel-Logik (BotAI, Snapshots) ---
var slot := 0
var team := 0
var active := true
var respawn_timer := 0.0

var pos: Vector3:
	get:
		return global_position
var vel: Vector3:
	get:
		return linear_velocity
var yaw: float:
	get:
		return atan2(forward_dir().z, forward_dir().x)
var on_ground: bool:
	get:
		return grounded
var pitch: float:
	get:
		return pitch_visual
var roll: float:
	get:
		return roll_visual

var _wheels: Array = []
var _prev_jump := false
var _last_surface := Vector3.UP
var _wheel_spin := 0.0
var _jump_hold_timer := 0.0
var _since_first_jump := 0.0
var _airborne_lock := 0.0
var _flip_timer := 0.0
var _flip_axis := Vector3.ZERO


func _ready() -> void:
	mass = VEHICLE_MASS
	gravity_scale = 0.0
	linear_damp = 0.02
	angular_damp = 0.35
	collision_layer = 2
	collision_mask = 1 | 2 | 4
	contact_monitor = true
	max_contacts_reported = 8
	continuous_cd = true

	var shape := BoxShape3D.new()
	shape.size = Vector3(WIDTH, HEIGHT, LENGTH)
	var col := CollisionShape3D.new()
	col.shape = shape
	add_child(col)

	var mat := PhysicsMaterial.new()
	mat.friction = 0.2
	mat.bounce = 0.1
	physics_material_override = mat

	# Radaufhängungspunkte (lokal): x = rechts, y = hoch, z = hinten (vorne = -z)
	var fx := WIDTH * 0.5
	var fz := LENGTH * 0.36
	_wheels = [
		{"anchor": Vector3(-fx, -0.1, -fz), "front": true, "mesh": null, "pivot": null, "spinner": null, "dist": SUSPENSION_MAX, "steer": 0.0, "contact_pos": Vector3.ZERO, "contact_normal": Vector3.UP, "slip": 0.0},
		{"anchor": Vector3(fx, -0.1, -fz), "front": true, "mesh": null, "pivot": null, "spinner": null, "dist": SUSPENSION_MAX, "steer": 0.0, "contact_pos": Vector3.ZERO, "contact_normal": Vector3.UP, "slip": 0.0},
		{"anchor": Vector3(-fx, -0.1, fz), "front": false, "mesh": null, "pivot": null, "spinner": null, "dist": SUSPENSION_MAX, "steer": 0.0, "contact_pos": Vector3.ZERO, "contact_normal": Vector3.UP, "slip": 0.0},
		{"anchor": Vector3(fx, -0.1, fz), "front": false, "mesh": null, "pivot": null, "spinner": null, "dist": SUSPENSION_MAX, "steer": 0.0, "contact_pos": Vector3.ZERO, "contact_normal": Vector3.UP, "slip": 0.0},
	]
	_build_visuals()
	body_entered.connect(_on_body_entered)


func _build_visuals() -> void:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.16, 0.45, 1.0)
	mat.metallic = 0.4
	mat.roughness = 0.4
	mat.emission_enabled = true
	mat.emission = Color(0.1, 0.3, 0.9)
	mat.emission_energy_multiplier = 0.4

	var body := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(WIDTH, HEIGHT * 0.55, LENGTH)
	body.mesh = bm
	body.material_override = mat
	add_child(body)

	var cabin := MeshInstance3D.new()
	var cm := BoxMesh.new()
	cm.size = Vector3(WIDTH * 0.72, HEIGHT * 0.42, LENGTH * 0.45)
	cabin.mesh = cm
	cabin.material_override = mat
	cabin.position = Vector3(0, HEIGHT * 0.48, 0.1)
	add_child(cabin)

	var wheel_mat := StandardMaterial3D.new()
	wheel_mat.albedo_color = Color(0.05, 0.05, 0.06)
	wheel_mat.roughness = 0.9
	for i in range(_wheels.size()):
		var pivot := Node3D.new()
		pivot.position = _wheels[i].anchor
		add_child(pivot)
		var spinner := Node3D.new()
		pivot.add_child(spinner)
		var wheel := MeshInstance3D.new()
		var wm := CylinderMesh.new()
		wm.top_radius = WHEEL_RADIUS
		wm.bottom_radius = WHEEL_RADIUS
		wm.height = 0.22
		wm.radial_segments = 16
		wheel.mesh = wm
		wheel.material_override = wheel_mat
		wheel.rotation_degrees = Vector3(0, 0, 90)
		spinner.add_child(wheel)
		_wheels[i]["pivot"] = pivot
		_wheels[i]["spinner"] = spinner
		_wheels[i]["mesh"] = wheel


func forward_dir() -> Vector3:
	return -global_transform.basis.z


func up_dir() -> Vector3:
	return global_transform.basis.y


func speed() -> float:
	return linear_velocity.length()


func _physics_process(dt: float) -> void:
	if _wheels.is_empty():
		return
	var throttle := clampf(float(input.get("throttle", 0.0)), -1.0, 1.0)
	var steer := clampf(float(input.get("steer", 0.0)), -1.0, 1.0)
	var jump: bool = bool(input.get("jump", false))
	var want_boost: bool = bool(input.get("boost", false))
	var drift: bool = bool(input.get("drift", false))
	var air_roll := clampf(float(input.get("air_roll", 0.0)), -1.0, 1.0)
	var jump_pressed := jump and not _prev_jump
	_prev_jump = jump
	boosting = false
	if _airborne_lock > 0.0:
		_airborne_lock = maxf(0.0, _airborne_lock - dt)

	var basis := global_transform.basis
	var up := basis.y
	var fwd := forward_dir()
	var contacts := 0
	var normal_sum := Vector3.ZERO

	# --- Radaufhängung und Reifenkräfte ---
	for w in _wheels:
		if _airborne_lock > 0.0:
			# Direkt nach einem Sprung keine Bodenkräfte mehr (wie im Original)
			w["dist"] = SUSPENSION_MAX
			w["steer"] = 0.0
			w["slip"] = 0.0
			continue
		var anchor_local: Vector3 = w.anchor
		var anchor_world: Vector3 = global_transform * anchor_local
		var ray_to: Vector3 = anchor_world - up * SUSPENSION_MAX
		var query := PhysicsRayQueryParameters3D.create(anchor_world, ray_to, 1)
		query.exclude = [get_rid()]
		var hit := get_world_3d().direct_space_state.intersect_ray(query)
		if hit.is_empty():
			w["dist"] = SUSPENSION_MAX
			w["steer"] = 0.0
			w["slip"] = 0.0
			continue

		var normal: Vector3 = hit.normal
		var dist: float = (hit.position - anchor_world).length()
		var compression: float = clampf(SUSPENSION_MAX - dist, 0.0, SUSPENSION_MAX)
		contacts += 1
		normal_sum += normal
		last_contact_time = float(Time.get_ticks_msec()) / 1000.0
		_last_surface = normal

		# Feder und Dämpfer entlang der Aufhängungsachse
		var point_vel: Vector3 = linear_velocity + angular_velocity.cross(anchor_world - global_position)
		var spring_force: float = compression * SUSPENSION_K
		var vel_up: float = point_vel.dot(up)
		var damper_force: float = -vel_up * SUSPENSION_DAMP
		var total_up: float = maxf(0.0, spring_force + damper_force)
		apply_force(up * total_up, anchor_world - global_position)

		# Radkoordinaten auf der Kontaktebene
		var f: Vector3 = fwd - normal * fwd.dot(normal)
		if f.length() < 0.05:
			f = basis.x - normal * basis.x.dot(normal)
		f = f.normalized()
		var steer_angle := 0.0
		if bool(w.front):
			steer_angle = steer * MAX_STEER / (1.0 + speed() * STEER_SPEED_FALLOFF)
		if absf(steer_angle) > 0.001:
			f = f.rotated(up, -steer_angle).normalized()
		var right: Vector3 = f.cross(normal).normalized()

		var vf: float = point_vel.dot(f)
		var vr: float = point_vel.dot(right)

		# Längskraft: Gas (dokumentierte RL-Kurve), Bremse, Rollwiderstand
		var f_long := 0.0
		if throttle > 0.01:
			if vf < -0.5:
				f_long = BRAKE_ACCEL * VEHICLE_MASS * 0.25 * throttle
			else:
				f_long = _engine_accel(vf) * VEHICLE_MASS * 0.25 * throttle
		elif throttle < -0.01:
			if vf > 0.5:
				f_long = BRAKE_ACCEL * VEHICLE_MASS * 0.25 * throttle
			else:
				f_long = -_engine_accel(-vf) * VEHICLE_MASS * 0.25 * (-throttle)
		else:
			if absf(vf) > 0.05:
				f_long = -signf(vf) * COAST_DECEL * VEHICLE_MASS * 0.25

		# Querkraft (Haftung)
		var grip := GRIP_DRIFT if drift else GRIP_LAT
		var f_lat := -vr * grip

		# Friction Circle
		var mu := FRICTION_MU_DRIFT if drift else FRICTION_MU
		var max_f := mu * maxf(total_up, 1.0)
		var mag := Vector2(f_long, f_lat).length()
		if mag > max_f and mag > 0.001:
			var scale := max_f / mag
			f_long *= scale
			f_lat *= scale

		# Antriebskräfte auf Schwerpunkthöhe angreifen lassen (kein Wheelie durch Drehmoment),
		# Lenkmoment bleibt über den seitlichen Versatz erhalten.
		var anchor_off: Vector3 = anchor_world - global_position
		var force_point: Vector3 = global_position + (anchor_off - up * anchor_off.dot(up))
		apply_force(f * f_long + right * f_lat, force_point - global_position)
		# Daten für die Ansicht (Radstellung, Aufhängung, Reifenspuren)
		w["dist"] = dist
		w["steer"] = steer_angle
		w["contact_pos"] = hit.position
		w["contact_normal"] = normal
		w["slip"] = absf(vr)

	# --- Kontaktstatus ---
	grounded = contacts > 0 and (float(Time.get_ticks_msec()) / 1000.0 - last_contact_time) < CONTACT_MEMORY
	if contacts > 0:
		contact_normal = normal_sum.normalized()

	# --- Schwerkraft: zur Kontaktfläche (Wand/Decke) oder nach unten ---
	var gdir := Vector3.DOWN
	if grounded:
		gdir = -contact_normal
	apply_central_force(gdir * VEHICLE_MASS * GRAVITY)

	# --- Sprung / Doppelsprung / Flip (RL-Werte) ---
	if not grounded:
		_since_first_jump += dt
	if jump_pressed:
		if grounded:
			apply_central_impulse(up * JUMP_IMPULSE * VEHICLE_MASS)
			grounded = false
			can_double_jump = true
			_jump_hold_timer = JUMP_HOLD_TIME
			_since_first_jump = 0.0
			_airborne_lock = 0.15
			just_jumped = true
		elif can_double_jump and _since_first_jump <= DOUBLE_JUMP_MAX_DELAY:
			can_double_jump = false
			_jump_hold_timer = 0.0
			just_jumped = true
			var dir_f := throttle
			var dir_s := steer
			if absf(dir_f) > 0.2 or absf(dir_s) > 0.2:
				var flip_dir := (fwd * dir_f + basis.x * dir_s).normalized()
				var imp := FLIP_IMPULSE
				if dir_f < -0.2 and absf(dir_f) >= absf(dir_s):
					imp = FLIP_IMPULSE_BACK
				apply_central_impulse(flip_dir * imp * VEHICLE_MASS)
				var axis := basis.x if absf(dir_f) >= absf(dir_s) else basis.z
				var rot_dir := -signf(dir_f) if absf(dir_f) >= absf(dir_s) else signf(dir_s)
				_flip_axis = axis * rot_dir
				_flip_timer = FLIP_TIME
				apply_central_impulse(up * 0.5 * VEHICLE_MASS)
			else:
				apply_central_impulse(up * DOUBLE_JUMP_IMPULSE * VEHICLE_MASS)
	# Gehaltener Sprung: zusätzliche Beschleunigung für maximal 0,2 s
	if _jump_hold_timer > 0.0 and not grounded:
		if jump:
			_jump_hold_timer = maxf(0.0, _jump_hold_timer - dt)
			apply_central_force(up * JUMP_HOLD_ACCEL * VEHICLE_MASS)
		else:
			_jump_hold_timer = 0.0

	# --- Flip-Drehung: volle Umdrehung in 0,65 s (RL: dodge torque time) ---
	if _flip_timer > 0.0:
		_flip_timer = maxf(0.0, _flip_timer - dt)
		angular_velocity = _flip_axis * FLIP_RATE

	# --- Luftkontrolle (RL-Drehmomente, max. 5,5 rad/s) ---
	if not grounded:
		apply_torque(basis.x * (-throttle) * AIR_TORQUE_PITCH)
		apply_torque(basis.y * (-steer) * AIR_TORQUE_YAW)
		apply_torque(basis.z * air_roll * AIR_TORQUE_ROLL)
		pitch_visual = clampf(pitch_visual - throttle * 2.0 * dt, -0.9, 0.9)
		roll_visual = clampf(roll_visual + air_roll * 4.0 * dt, -1.2, 1.2)
	else:
		pitch_visual = 0.0
		roll_visual = 0.0
	# Luftdämpfung: Drehung klingt ohne Eingabe ab (stabilisiert Flips)
	if not grounded and _flip_timer <= 0.0:
		angular_velocity *= exp(-1.8 * dt)
	var av := angular_velocity.length()
	if av > MAX_ANG_SPEED and _flip_timer <= 0.0:
		angular_velocity = angular_velocity / av * MAX_ANG_SPEED

	# --- Boost (RL: 991,666 uu/s² am Boden, 1058,333 uu/s² in der Luft) ---
	if want_boost and boost > 0.0:
		boost = maxf(0.0, boost - BOOST_CONSUME * dt)
		boosting = true
		var bacc := BOOST_ACCEL if grounded else BOOST_ACCEL_AIR
		apply_central_force(fwd * bacc * VEHICLE_MASS)

	# --- Geschwindigkeitsbegrenzung (RL: 2300 uu/s Boost-Kappe, 1410 uu/s Gas) ---
	var sp := speed()
	if sp > BOOST_MAX_SPEED:
		linear_velocity = linear_velocity / sp * BOOST_MAX_SPEED
	elif sp > MAX_SPEED and not (want_boost and boost > 0.0):
		# Über der Gas-Höchstgeschwindigkeit (z. B. nach Boost): sanft abbauen
		var new_sp := maxf(MAX_SPEED, sp - 10.0 * dt)
		linear_velocity = linear_velocity / sp * new_sp
	# Rückwärts begrenzen
	var vfwd := linear_velocity.dot(fwd)
	if vfwd < -REVERSE_MAX:
		linear_velocity -= fwd * (vfwd + REVERSE_MAX)

	supersonic = speed() >= SUPERSONIC_SPEED
	_update_wheel_visuals(dt)


func _engine_accel(v: float) -> float:
	# Dokumentierte Gas-Kurve (RL): 1600 uu/s² bei 0, 160 uu/s² bei 1400 uu/s, 0 ab 1410 uu/s
	var a := absf(v)
	if a <= ENGINE_SPEED_FULL:
		return ENGINE_ACCEL_0 + (ENGINE_ACCEL_14 - ENGINE_ACCEL_0) * (a / ENGINE_SPEED_FULL)
	if a < MAX_SPEED:
		return ENGINE_ACCEL_14 * (MAX_SPEED - a) / (MAX_SPEED - ENGINE_SPEED_FULL)
	return 0.0


func _update_wheel_visuals(dt: float) -> void:
	# Räder sichtbar drehen und die Federung nachführen (nur Darstellung)
	var vfwd := linear_velocity.dot(forward_dir())
	_wheel_spin = wrapf(_wheel_spin + (vfwd / WHEEL_RADIUS) * dt, -PI * 8.0, PI * 8.0)
	for w in _wheels:
		var pivot: Node3D = w.get("pivot")
		var spinner: Node3D = w.get("spinner")
		if pivot == null or spinner == null:
			continue
		var dist: float = float(w.get("dist", SUSPENSION_MAX))
		spinner.position = Vector3(0.0, -(dist - WHEEL_RADIUS), 0.0)
		pivot.rotation.y = float(w.get("steer", 0.0))
		spinner.rotation.x = _wheel_spin


func get_skid_points() -> Array:
	## Kontaktpunkte der Räder, an denen aktuell Reifenspuren entstehen sollen.
	var out: Array = []
	var drifting: bool = bool(input.get("drift", false))
	for w in _wheels:
		if float(w.get("dist", SUSPENSION_MAX)) >= SUSPENSION_MAX - 0.01:
			continue
		var slip: float = float(w.get("slip", 0.0))
		if drifting or slip > 3.0:
			out.append({"pos": w.get("contact_pos", Vector3.ZERO), "normal": w.get("contact_normal", Vector3.UP)})
	return out


func reset_vehicle(pos: Vector3, basis: Basis) -> void:
	global_transform = Transform3D(basis, pos)
	linear_velocity = Vector3.ZERO
	angular_velocity = Vector3.ZERO
	sleeping = false
	boost = BOOST_START
	can_double_jump = true
	grounded = false
	last_contact_time = -10.0
	_prev_jump = false
	pitch_visual = 0.0
	roll_visual = 0.0
	boosting = false
	_wheel_spin = 0.0
	_jump_hold_timer = 0.0
	_since_first_jump = 0.0
	_airborne_lock = 0.0
	_flip_timer = 0.0
	_flip_axis = Vector3.ZERO
	for w in _wheels:
		w["dist"] = SUSPENSION_MAX
		w["steer"] = 0.0
		w["slip"] = 0.0


func _on_body_entered(body: Node) -> void:
	if ball_ref != null and body == ball_ref:
		var n: Vector3 = (ball_ref.global_position - global_position).normalized()
		var rel: Vector3 = ball_ref.linear_velocity - linear_velocity
		var vn := rel.dot(n)
		if vn < 0.0:
			var bonus := 4.0
			if bool(input.get("boost", false)) and boost > 0.0:
				bonus += 6.0
			if supersonic:
				bonus += 6.0
			# Trefferimpuls nach RL-Prinzip: Faktor steigt mit Relativgeschwindigkeit (ca. 1,3 → 2,0)
			var rel_speed := clampf(-vn / 23.0, 0.0, 1.0)
			var push_factor := lerpf(1.3, 2.0, rel_speed)
			var impulse_vec: Vector3 = n * (-vn * push_factor + bonus)
			var new_v: Vector3 = ball_ref.linear_velocity + impulse_vec + Vector3.UP * 1.2
			if new_v.length() > 60.0:
				new_v = new_v.normalized() * 60.0
			ball_ref.linear_velocity = new_v
