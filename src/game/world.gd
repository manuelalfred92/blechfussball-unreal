extends Node3D
## 3D-Darstellung: Arena, Fahrzeuge, Ball, Boost-Pads, Kamera und Audio.
## Enthält keine autoritative Spiellogik; die Ansicht folgt den Zielzuständen
## des Hosts (bzw. den Snapshot-Zielen der Clients).

const Cfg = preload("res://src/config.gd")
const BoostPads = preload("res://src/sim/boost_pads.gd")

var roster: Array = []
var team_size := 1
var local_slot := 0
var ballcam := false
var settings: Dictionary = {
	"cam_dist": 2.9, "cam_height": 1.15, "cam_fov": 82.0,
	"sfx_volume": 0.8, "master_volume": 0.9,
}

var car_nodes: Dictionary = {}
var pad_nodes: Array = []
var ball_node: MeshInstance3D = null
var cam: Camera3D = null
var cam_pos := Vector3(0, 10, -28)
var cam_look := Vector3.ZERO

var targets: Dictionary = {}
var ball_target_pos := Vector3(0, Cfg.BALL_RADIUS, 0)
var ball_target_vel := Vector3.ZERO
var ball_extrapolate := 0.0
# Modell zeigt nach +X, Physik-Fahrzeug nach -Z → 90°-Versatz um Y
var _model_quat_offset := Quaternion(Vector3.UP, PI * 0.5)

var _audio_players: Array = []
var _audio_next := 0
var _sounds: Dictionary = {}
var _engine_player: AudioStreamPlayer = null
var _pad_layout: Array = []


func setup(roster_data: Array, slot: int, settings_dict: Dictionary) -> void:
	roster = roster_data.duplicate(true)
	local_slot = slot
	team_size = int(roster.size() / 2)
	settings = settings_dict
	_build_environment()
	_build_arena()
	_build_pads()
	_build_ball()
	_build_cars()
	_build_audio()
	_apply_audio_settings()


# ------------------------------------------------------------------ Aufbau

func _mat(color: Color, emission: float = 0.0, alpha: float = 1.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(color.r, color.g, color.b, alpha)
	if alpha < 1.0:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	if emission > 0.0:
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = emission
	return m


func _box(size: Vector3, pos: Vector3, material: Material, parent: Node = null) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mi.mesh = bm
	mi.material_override = material
	mi.position = pos
	if parent == null:
		add_child(mi)
	else:
		parent.add_child(mi)
	return mi


func _build_environment() -> void:
	var env_node := WorldEnvironment.new()
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	var sky := Sky.new()
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.05, 0.09, 0.16)
	sky_mat.sky_horizon_color = Color(0.16, 0.22, 0.32)
	sky_mat.ground_bottom_color = Color(0.03, 0.04, 0.06)
	sky_mat.ground_horizon_color = Color(0.10, 0.13, 0.18)
	sky.sky_material = sky_mat
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 0.7
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.glow_enabled = false
	env_node.environment = env
	add_child(env_node)

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55.0, 35.0, 0.0)
	sun.light_energy = 1.4
	sun.shadow_enabled = false
	add_child(sun)

	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-35.0, -140.0, 0.0)
	fill.light_energy = 0.5
	fill.light_color = Color(0.7, 0.8, 1.0)
	add_child(fill)


func _build_arena() -> void:
	var hx := Cfg.FIELD_HALF_LENGTH
	var hz := Cfg.FIELD_HALF_WIDTH
	var h := Cfg.FIELD_HEIGHT
	var ghw := Cfg.GOAL_HALF_WIDTH
	var gh := Cfg.GOAL_HEIGHT
	var gd := Cfg.GOAL_DEPTH

	# Boden
	_box(Vector3(Cfg.FIELD_LENGTH, 0.5, Cfg.FIELD_WIDTH), Vector3(0, -0.25, 0), _mat(Color(0.07, 0.13, 0.15)))
	# Teamhälften dezent eingefärbt
	_box(Vector3(hx - 0.2, 0.02, Cfg.FIELD_WIDTH - 0.2), Vector3(-hx * 0.5, 0.01, 0), _mat(Color(0.15, 0.4, 1.0), 0.0, 0.10))
	_box(Vector3(hx - 0.2, 0.02, Cfg.FIELD_WIDTH - 0.2), Vector3(hx * 0.5, 0.01, 0), _mat(Color(1.0, 0.45, 0.1), 0.0, 0.10))
	# Mittellinie
	_box(Vector3(0.5, 0.03, Cfg.FIELD_WIDTH), Vector3(0, 0.02, 0), _mat(Color(0.85, 0.92, 1.0), 0.2, 0.75))
	# Mittelkreis
	var ring := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 18.2
	torus.outer_radius = 18.6
	ring.mesh = torus
	ring.material_override = _mat(Color(0.85, 0.92, 1.0), 0.2, 0.75)
	ring.rotation_degrees = Vector3(90, 0, 0)
	ring.position = Vector3(0, 0.03, 0)
	add_child(ring)

	# Spielfeldlinien (Umrandung)
	var line_mat := _mat(Color(0.85, 0.92, 1.0), 0.2, 0.6)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.03, 0.4), Vector3(0, 0.02, -hz + 0.3), line_mat)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.03, 0.4), Vector3(0, 0.02, hz - 0.3), line_mat)
	_box(Vector3(0.4, 0.03, Cfg.FIELD_WIDTH), Vector3(-hx + 0.3, 0.02, 0), line_mat)
	_box(Vector3(0.4, 0.03, Cfg.FIELD_WIDTH), Vector3(hx - 0.3, 0.02, 0), line_mat)

	# Wände (durchscheinend) und Decke
	var wall_mat := _mat(Color(0.55, 0.75, 1.0), 0.0, 0.10)
	_box(Vector3(Cfg.FIELD_LENGTH, h, 0.3), Vector3(0, h * 0.5, -hz), wall_mat)
	_box(Vector3(Cfg.FIELD_LENGTH, h, 0.3), Vector3(0, h * 0.5, hz), wall_mat)
	_box(Vector3(0.3, h, Cfg.FIELD_WIDTH), Vector3(-hx, h * 0.5, 0), wall_mat)
	_box(Vector3(0.3, h, Cfg.FIELD_WIDTH), Vector3(hx, h * 0.5, 0), wall_mat)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.3, Cfg.FIELD_WIDTH), Vector3(0, h, 0), _mat(Color(0.6, 0.8, 1.0), 0.0, 0.08))

	# Wandkanten als helle Rahmen
	var frame_mat := _mat(Color(0.8, 0.9, 1.0), 0.4, 0.65)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.35, 0.35), Vector3(0, 0.17, -hz), frame_mat)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.35, 0.35), Vector3(0, 0.17, hz), frame_mat)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.35, 0.35), Vector3(0, h - 0.17, -hz), frame_mat)
	_box(Vector3(Cfg.FIELD_LENGTH, 0.35, 0.35), Vector3(0, h - 0.17, hz), frame_mat)
	_box(Vector3(0.35, 0.35, Cfg.FIELD_WIDTH), Vector3(-hx, h - 0.17, 0), frame_mat)
	_box(Vector3(0.35, 0.35, Cfg.FIELD_WIDTH), Vector3(hx, h - 0.17, 0), frame_mat)

	# RL-Ecken: 45°-Abschrägungen (|X|+|Z| = 80,64 m)
	var corner_sum := 80.64
	for sx in [-1.0, 1.0]:
		for sz in [-1.0, 1.0]:
			var ax: float = sx * (corner_sum - hz)
			var az: float = sz * (corner_sum - hx)
			var mid_x: float = (ax + sx * hx) * 0.5
			var mid_z: float = (sz * hz + az) * 0.5
			var seg_len: float = Vector2(sx * (hx - absf(ax)), sz * (hz - absf(az))).length()
			var crot := atan2(sz, sx)
			_box_rot(Vector3(seg_len, h, 0.3), Vector3(mid_x, h * 0.5, mid_z), crot, wall_mat)
			_box_rot(Vector3(seg_len, 0.35, 0.35), Vector3(mid_x, 0.17, mid_z), crot, frame_mat)
			_box_rot(Vector3(seg_len, 0.35, 0.35), Vector3(mid_x, h - 0.17, mid_z), crot, frame_mat)

	# Wandrampen am Wandfuß (45°, 1,8 m hoch/tief, wie RL-Übergang)
	var rd := 0.9
	var rt := 0.106
	var rlen := 2.55
	var ramp_mat := _mat(Color(0.75, 0.8, 0.9), 0.0, 0.16)
	_box_euler(Vector3(Cfg.FIELD_LENGTH, 0.3, rlen), Vector3(0, rd - rt, (hz - rd) + rt), Vector3(-PI * 0.25, 0, 0), ramp_mat)
	_box_euler(Vector3(Cfg.FIELD_LENGTH, 0.3, rlen), Vector3(0, rd - rt, -((hz - rd) + rt)), Vector3(PI * 0.25, 0, 0), ramp_mat)
	var seg_ramp: float = hz - ghw
	var rz := (hz + ghw) * 0.5
	for sz in [-1.0, 1.0]:
		_box_euler(Vector3(rlen, 0.3, seg_ramp), Vector3((hx - rd) + rt, rd - rt, float(sz) * rz), Vector3(0, 0, PI * 0.25), ramp_mat)
		_box_euler(Vector3(rlen, 0.3, seg_ramp), Vector3(-((hx - rd) + rt), rd - rt, float(sz) * rz), Vector3(0, 0, -PI * 0.25), ramp_mat)

	# Tore: Rahmen, Pfosten, Querlatte, Netzraum
	_build_goal(-hx, Color(0.15, 0.45, 1.0), ghw, gh, gd)
	_build_goal(hx, Color(1.0, 0.45, 0.1), ghw, gh, gd)

	# Stadionkulisse außerhalb des Spielfelds
	var stand_mat := _mat(Color(0.05, 0.07, 0.10))
	_box(Vector3(Cfg.FIELD_LENGTH + 30.0, 6.0, 8.0), Vector3(0, 3.0, -hz - 14.0), stand_mat)
	_box(Vector3(Cfg.FIELD_LENGTH + 30.0, 6.0, 8.0), Vector3(0, 3.0, hz + 14.0), stand_mat)
	_box(Vector3(8.0, 6.0, Cfg.FIELD_WIDTH + 30.0), Vector3(-hx - 14.0, 3.0, 0), stand_mat)
	_box(Vector3(8.0, 6.0, Cfg.FIELD_WIDTH + 30.0), Vector3(hx + 14.0, 3.0, 0), stand_mat)
	# Tribünenbänder (dezent farbig)
	var seat_a := _mat(Color(0.10, 0.18, 0.32), 0.2, 0.9)
	var seat_b := _mat(Color(0.28, 0.14, 0.06), 0.2, 0.9)
	for lvl in range(3):
		var y := 1.2 + lvl * 1.6
		var m := seat_a if lvl % 2 == 0 else seat_b
		_box(Vector3(Cfg.FIELD_LENGTH + 28.0, 0.5, 0.6), Vector3(0, y, -hz - 10.6 - lvl * 1.0), m)
		_box(Vector3(Cfg.FIELD_LENGTH + 28.0, 0.5, 0.6), Vector3(0, y, hz + 10.6 + lvl * 1.0), m)
		_box(Vector3(0.6, 0.5, Cfg.FIELD_WIDTH + 28.0), Vector3(-hx - 10.6 - lvl * 1.0, y, 0), m)
		_box(Vector3(0.6, 0.5, Cfg.FIELD_WIDTH + 28.0), Vector3(hx + 10.6 + lvl * 1.0, y, 0), m)
	var trim_mat := _mat(Color(0.25, 0.4, 0.6), 0.6)
	_box(Vector3(Cfg.FIELD_LENGTH + 30.0, 0.4, 0.4), Vector3(0, 6.0, -hz - 10.0), trim_mat)
	_box(Vector3(Cfg.FIELD_LENGTH + 30.0, 0.4, 0.4), Vector3(0, 6.0, hz + 10.0), trim_mat)
	_box(Vector3(0.4, 0.4, Cfg.FIELD_WIDTH + 30.0), Vector3(-hx - 10.0, 6.0, 0), trim_mat)
	_box(Vector3(0.4, 0.4, Cfg.FIELD_WIDTH + 30.0), Vector3(hx + 10.0, 6.0, 0), trim_mat)

	# Kamera
	cam = Camera3D.new()
	cam.fov = float(settings.get("cam_fov", 82.0))
	cam.near = 0.05
	cam.far = 400.0
	add_child(cam)
	cam.current = true
	cam_pos = Vector3(0, 10, -28)
	cam_look = Vector3.ZERO
	cam.look_at_from_position(cam_pos, Vector3.ZERO, Vector3.UP)


func _box_rot(size: Vector3, pos: Vector3, rot_y: float, material: Material) -> MeshInstance3D:
	var mi := _box(size, pos, material)
	mi.rotation.y = rot_y
	return mi


func _box_euler(size: Vector3, pos: Vector3, euler: Vector3, material: Material) -> MeshInstance3D:
	var mi := _box(size, pos, material)
	mi.rotation = euler
	return mi


func _build_goal(x: float, color: Color, ghw: float, gh: float, gd: float) -> void:
	var sign_x := 1.0 if x > 0.0 else -1.0
	var frame_mat := _mat(color, 1.4)
	# Pfosten
	_box(Vector3(0.6, gh, 0.6), Vector3(x, gh * 0.5, -ghw), frame_mat)
	_box(Vector3(0.6, gh, 0.6), Vector3(x, gh * 0.5, ghw), frame_mat)
	# Querlatte
	_box(Vector3(0.6, 0.6, ghw * 2.0 + 0.6), Vector3(x, gh, 0), frame_mat)
	# Netzraum (durchscheinend)
	var net_mat := _mat(color, 0.35, 0.22)
	_box(Vector3(gd, gh, ghw * 2.0), Vector3(x + sign_x * gd * 0.5, gh * 0.5, 0), net_mat)
	# Bodenlinie vor dem Tor
	_box(Vector3(0.4, 0.04, ghw * 2.0), Vector3(x - sign_x * 0.4, 0.03, 0), _mat(color, 0.6, 0.8))


func _build_pads() -> void:
	var layout := BoostPads.new()
	_pad_layout = layout.pads
	for pad in _pad_layout:
		var mi := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		if pad.big:
			cyl.top_radius = 1.1
			cyl.bottom_radius = 1.1
			cyl.height = 0.25
		else:
			cyl.top_radius = 0.62
			cyl.bottom_radius = 0.62
			cyl.height = 0.18
		mi.mesh = cyl
		var col := Color(0.55, 0.45, 1.0) if pad.big else Color(1.0, 0.72, 0.2)
		mi.material_override = _mat(col, 1.6)
		mi.position = pad.pos + Vector3(0, cyl.height * 0.5 + 0.02, 0)
		add_child(mi)
		pad_nodes.append(mi)


func _build_ball() -> void:
	ball_node = MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = Cfg.BALL_RADIUS
	sm.height = Cfg.BALL_RADIUS * 2.0
	sm.radial_segments = 32
	sm.rings = 16
	ball_node.mesh = sm
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.92, 0.95, 1.0)
	mat.metallic = 0.55
	mat.roughness = 0.25
	mat.emission_enabled = true
	mat.emission = Color(0.75, 0.85, 1.0)
	mat.emission_energy_multiplier = 0.35
	ball_node.material_override = mat
	ball_node.position = Vector3(0, Cfg.BALL_RADIUS, 0)
	add_child(ball_node)


func _build_cars() -> void:
	for info in roster:
		_build_car(int(info.slot), info)


func _build_car(slot: int, info: Dictionary) -> void:
	var root := Node3D.new()
	root.name = "Car%d" % slot
	add_child(root)
	var is_blue := str(info.team) == "blue"
	var color := Color(0.12, 0.42, 1.0) if is_blue else Color(1.0, 0.42, 0.08)
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.metallic = 0.35
	mat.roughness = 0.4
	mat.emission_enabled = true
	mat.emission = color
	mat.emission_energy_multiplier = 0.3

	# Karosserie: Unterbau, Motorhaube, Kabine (Glas), Dach, Spoiler, Lichter
	var L := Cfg.CAR_LENGTH
	var W := Cfg.CAR_WIDTH
	var H := Cfg.CAR_HEIGHT
	_box(Vector3(L, H * 0.38, W), Vector3(0, -H * 0.06, 0), mat, root)
	_box(Vector3(L * 0.42, H * 0.22, W * 0.86), Vector3(L * 0.26, H * 0.20, 0), mat, root)
	var glass := StandardMaterial3D.new()
	glass.albedo_color = Color(0.04, 0.07, 0.12)
	glass.metallic = 0.7
	glass.roughness = 0.12
	_box(Vector3(L * 0.34, H * 0.34, W * 0.72), Vector3(-L * 0.05, H * 0.42, 0), glass, root)
	_box(Vector3(L * 0.30, H * 0.10, W * 0.66), Vector3(-L * 0.05, H * 0.62, 0), mat, root)
	_box(Vector3(0.06, 0.025, W * 0.9), Vector3(-L * 0.5, H * 0.56, 0), mat, root)
	_box(Vector3(0.05, H * 0.22, 0.06), Vector3(-L * 0.47, H * 0.44, W * 0.3), mat, root)
	_box(Vector3(0.05, H * 0.22, 0.06), Vector3(-L * 0.47, H * 0.44, -W * 0.3), mat, root)
	var light_mat := _mat(Color(1.0, 0.95, 0.8), 2.5)
	_box(Vector3(0.04, 0.05, W * 0.16), Vector3(L * 0.5, H * 0.06, W * 0.28), light_mat, root)
	_box(Vector3(0.04, 0.05, W * 0.16), Vector3(L * 0.5, H * 0.06, -W * 0.28), light_mat, root)
	var tail_mat := _mat(Color(1.0, 0.15, 0.1), 2.0)
	_box(Vector3(0.04, 0.05, W * 0.2), Vector3(-L * 0.5, H * 0.08, W * 0.26), tail_mat, root)
	_box(Vector3(0.04, 0.05, W * 0.2), Vector3(-L * 0.5, H * 0.08, -W * 0.26), tail_mat, root)
	# Räder (an die RL-Hitbox angepasst: Radradius ~ 45 % der Fahrzeughöhe) mit Felgen
	var wheel_mat := StandardMaterial3D.new()
	wheel_mat.albedo_color = Color(0.05, 0.05, 0.06)
	wheel_mat.roughness = 0.9
	var rim_mat := StandardMaterial3D.new()
	rim_mat.albedo_color = Color(0.55, 0.58, 0.62)
	rim_mat.metallic = 0.8
	rim_mat.roughness = 0.3
	var wheel_r := H * 0.45
	var wheel_w := W * 0.14
	var wheel_y := -(H * 0.5 + wheel_r * 0.25)
	for wx in [-L * 0.31, L * 0.31]:
		for wz in [-W * 0.5, W * 0.5]:
			var wheel := MeshInstance3D.new()
			var wm := CylinderMesh.new()
			wm.top_radius = wheel_r
			wm.bottom_radius = wheel_r
			wm.height = wheel_w
			wm.radial_segments = 18
			wheel.mesh = wm
			wheel.material_override = wheel_mat
			wheel.rotation_degrees = Vector3(90, 0, 0)
			wheel.position = Vector3(wx, wheel_y, wz)
			root.add_child(wheel)
			var rim := MeshInstance3D.new()
			var rm := CylinderMesh.new()
			rm.top_radius = wheel_r * 0.55
			rm.bottom_radius = wheel_r * 0.55
			rm.height = wheel_w * 1.06
			rm.radial_segments = 12
			rim.mesh = rm
			rim.material_override = rim_mat
			rim.rotation_degrees = Vector3(90, 0, 0)
			rim.position = wheel.position
			root.add_child(rim)
	# Namensschild
	var label := Label3D.new()
	label.text = str(info.name)
	label.position = Vector3(0, Cfg.CAR_LENGTH * 0.75, 0)
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.font_size = 36
	label.pixel_size = 0.006
	label.modulate = color.lightened(0.35)
	label.outline_size = 8
	label.no_depth_test = true
	root.add_child(label)
	# Boost-Flamme
	var flame := MeshInstance3D.new()
	var cone := CylinderMesh.new()
	cone.top_radius = 0.0
	cone.bottom_radius = Cfg.CAR_HEIGHT * 0.4
	cone.height = Cfg.CAR_LENGTH * 0.75
	cone.radial_segments = 10
	flame.mesh = cone
	flame.material_override = _mat(Color(1.0, 0.65, 0.15), 3.0)
	flame.rotation_degrees = Vector3(0, 0, 90)
	flame.position = Vector3(-Cfg.CAR_LENGTH * 0.5 - Cfg.CAR_LENGTH * 0.35, 0, 0)
	flame.visible = false
	root.add_child(flame)

	car_nodes[slot] = {"root": root, "flame": flame, "label": label}
	targets[slot] = {"pos": Vector3.ZERO, "yaw": 0.0, "active": true, "boosting": false, "supersonic": false, "respawn": 0.0}


func update_roster(new_roster: Array) -> void:
	roster = new_roster.duplicate(true)
	for info in roster:
		var slot := int(info.slot)
		if car_nodes.has(slot):
			car_nodes[slot].label.text = str(info.name)


func _build_audio() -> void:
	_sounds["beep"] = _make_wav(440.0, 0.12, 0.5, 440.0)
	_sounds["go"] = _make_wav(880.0, 0.30, 0.6, 880.0)
	_sounds["goal"] = _make_wav(220.0, 0.70, 0.6, 880.0)
	_sounds["hit"] = _make_wav(140.0, 0.14, 0.7, 50.0)
	_sounds["jump"] = _make_wav(300.0, 0.10, 0.4, 520.0)
	_sounds["pickup"] = _make_wav(620.0, 0.09, 0.4, 900.0)
	_sounds["demo"] = _make_wav(90.0, 0.45, 0.8, 30.0)
	for i in range(8):
		var p := AudioStreamPlayer.new()
		add_child(p)
		_audio_players.append(p)
	_engine_player = AudioStreamPlayer.new()
	_engine_player.stream = _make_wav(100.0, 0.5, 0.22, 100.0, true)
	_engine_player.volume_db = -60.0
	add_child(_engine_player)
	_engine_player.play()


func _make_wav(freq_start: float, duration: float, vol: float, freq_end: float, loop: bool = false) -> AudioStreamWAV:
	var rate := 22050
	var n := int(duration * rate)
	var data := PackedByteArray()
	data.resize(n * 2)
	var phase := 0.0
	for i in range(n):
		var t := float(i) / float(n)
		var f := lerpf(freq_start, freq_end, t)
		phase += TAU * f / float(rate)
		var env := 1.0
		if not loop:
			env = (1.0 - t) * minf(1.0, float(i) / float(rate * 0.01))
		var s := sin(phase) * vol * env
		var v := int(clampf(s, -1.0, 1.0) * 32767.0)
		data.encode_s16(i * 2, v)
	var wav := AudioStreamWAV.new()
	wav.format = AudioStreamWAV.FORMAT_16_BITS
	wav.mix_rate = rate
	wav.stereo = false
	wav.data = data
	if loop:
		wav.loop_mode = AudioStreamWAV.LOOP_FORWARD
		wav.loop_begin = 0
		wav.loop_end = n
	return wav


func _apply_audio_settings() -> void:
	var master := clampf(float(settings.get("master_volume", 0.9)), 0.0, 1.0)
	AudioServer.set_bus_volume_db(0, linear_to_db(maxf(master, 0.0001)))
	AudioServer.set_bus_mute(0, master <= 0.001)


func play_sound(sound_name: String, pitch: float = 1.0) -> void:
	if not _sounds.has(sound_name) or _audio_players.is_empty():
		return
	var sfx := clampf(float(settings.get("sfx_volume", 0.8)), 0.0, 1.0)
	if sfx <= 0.001:
		return
	var p: AudioStreamPlayer = _audio_players[_audio_next % _audio_players.size()]
	_audio_next += 1
	p.stream = _sounds[sound_name]
	p.volume_db = linear_to_db(maxf(sfx, 0.0001))
	p.pitch_scale = pitch
	p.play()


# ------------------------------------------------------------------ Zustände

func _set_car_target(slot: int, pos: Vector3, vel: Vector3, yaw: float, boost: float, flags: int, respawn: float, pitch: float = 0.0, roll: float = 0.0, quat: Variant = null) -> void:
	if not targets.has(slot):
		return
	var t: Dictionary = targets[slot]
	t.pos = pos
	t.yaw = yaw
	t.active = (flags & 8) != 0
	t.boosting = (flags & 4) != 0
	t.supersonic = (flags & 2) != 0
	t.respawn = respawn
	t.pitch = pitch
	t.roll = roll
	if quat != null and quat is Quaternion:
		t["quat"] = quat
	else:
		t.erase("quat")


func apply_host_state(sim) -> void:
	ball_target_pos = sim.ball.pos
	ball_target_vel = sim.ball.vel
	ball_extrapolate = 0.0
	for i in range(sim.cars.size()):
		var car = sim.cars[i]
		var flags := 0
		if car.on_ground:
			flags |= 1
		if car.supersonic:
			flags |= 2
		if car.boosting:
			flags |= 4
		if car.active and car.respawn_timer <= 0.0:
			flags |= 8
		var quat: Variant = null
		if car is Node3D:
			quat = car.global_transform.basis.get_rotation_quaternion()
		_set_car_target(i, car.pos, car.vel, car.yaw, car.boost, flags, car.respawn_timer, car.pitch, car.roll, quat)
	for i in range(mini(pad_nodes.size(), sim.pads.pads.size())):
		pad_nodes[i].visible = bool(sim.pads.pads[i].active)


func apply_snapshot(snap: Dictionary, local_pred: Dictionary) -> void:
	if snap.has("b"):
		var b: Array = snap.b
		ball_target_pos = Vector3(b[0], b[1], b[2])
		ball_target_vel = Vector3(b[3], b[4], b[5])
		ball_extrapolate = 0.06
	if snap.has("c"):
		var cars_data: Array = snap.c
		for i in range(cars_data.size()):
			var c: Array = cars_data[i]
			if i == local_slot and not local_pred.is_empty():
				var flags := 0
				if local_pred.get("on_ground", true):
					flags |= 1
				if local_pred.get("supersonic", false):
					flags |= 2
				if local_pred.get("boosting", false):
					flags |= 4
				if local_pred.get("active", true):
					flags |= 8
				_set_car_target(i, local_pred.pos, local_pred.vel, local_pred.yaw, local_pred.boost, flags, local_pred.get("respawn", 0.0), float(local_pred.get("pitch", 0.0)), float(local_pred.get("roll", 0.0)))
			else:
				var cpitch := float(c[10]) if c.size() > 10 else 0.0
				var croll := float(c[11]) if c.size() > 11 else 0.0
				var cq: Variant = null
				if c.size() > 15:
					cq = Quaternion(float(c[12]), float(c[13]), float(c[14]), float(c[15]))
				_set_car_target(i, Vector3(c[0], c[1], c[2]), Vector3(c[3], c[4], c[5]), float(c[6]), float(c[7]), int(c[8]), float(c[9]), cpitch, croll, cq)
	if snap.has("p"):
		var pdata: Array = snap.p
		for i in range(mini(pad_nodes.size(), pdata.size())):
			pad_nodes[i].visible = int(pdata[i]) == 1


func refresh_roster_targets() -> void:
	pass


# ------------------------------------------------------------------ Darstellung

func update_render(dt: float) -> void:
	var k := 1.0 - exp(-18.0 * dt)
	for slot in car_nodes:
		var node: Node3D = car_nodes[slot].root
		var t: Dictionary = targets.get(slot, {})
		if t.is_empty():
			continue
		node.visible = bool(t.active)
		var tp: Vector3 = t.pos
		node.position = node.position.lerp(tp, k)
		if t.has("quat"):
			node.quaternion = node.quaternion.slerp(t["quat"] * _model_quat_offset, k)
		else:
			node.rotation.y = lerp_angle(node.rotation.y, -float(t.yaw), k)
			node.rotation.x = lerpf(node.rotation.x, float(t.get("pitch", 0.0)), k)
			node.rotation.z = lerpf(node.rotation.z, float(t.get("roll", 0.0)), k)
		car_nodes[slot].flame.visible = bool(t.boosting) and bool(t.active)
	if ball_node != null:
		var bp: Vector3 = ball_target_pos + ball_target_vel * ball_extrapolate
		ball_node.position = ball_node.position.lerp(bp, 1.0 - exp(-22.0 * dt))
	_update_camera(dt)
	_update_engine(dt)


func _update_camera(dt: float) -> void:
	if cam == null or not car_nodes.has(local_slot):
		return
	var node: Node3D = car_nodes[local_slot].root
	var car_pos: Vector3 = node.position
	var yaw: float = -node.rotation.y
	var fwd := Vector3(cos(yaw), 0.0, sin(yaw))
	var dist := float(settings.get("cam_dist", 2.9))
	var height := float(settings.get("cam_height", 1.15))
	var desired_pos: Vector3 = car_pos - fwd * dist + Vector3(0, height, 0)
	desired_pos.y = maxf(desired_pos.y, 0.6)
	desired_pos.x = clampf(desired_pos.x, -Cfg.FIELD_HALF_LENGTH + 0.5, Cfg.FIELD_HALF_LENGTH - 0.5)
	desired_pos.z = clampf(desired_pos.z, -Cfg.FIELD_HALF_WIDTH + 0.5, Cfg.FIELD_HALF_WIDTH - 0.5)
	var look_target: Vector3
	if ballcam and ball_node != null:
		look_target = ball_node.position
	else:
		look_target = car_pos + fwd * 3.0 + Vector3(0, 0.6, 0)
	cam_pos = cam_pos.lerp(desired_pos, 1.0 - exp(-10.0 * dt))
	cam_look = cam_look.lerp(look_target, 1.0 - exp(-16.0 * dt))
	cam.position = cam_pos
	if cam_pos.distance_to(cam_look) > 0.1:
		cam.look_at(cam_look, Vector3.UP)
	cam.fov = float(settings.get("cam_fov", 82.0))


func _update_engine(dt: float) -> void:
	if _engine_player == null or not car_nodes.has(local_slot):
		return
	var t: Dictionary = targets.get(local_slot, {})
	if t.is_empty():
		return
	var vel: Vector3 = Vector3.ZERO
	var tgt: Dictionary = targets[local_slot]
	# Geschwindigkeit aus Zielzustand ableiten (Host liefert sie nicht direkt in targets)
	var sp := 0.0
	if tgt.has("speed"):
		sp = float(tgt.speed)
	_engine_player.pitch_scale = clampf(0.75 + sp / 40.0, 0.6, 2.0)
	var sfx := clampf(float(settings.get("sfx_volume", 0.8)), 0.0, 1.0)
	var vol := sfx * (0.08 + sp / 80.0)
	_engine_player.volume_db = linear_to_db(maxf(vol, 0.0001)) - 14.0


func set_local_speed(speed_value: float) -> void:
	if targets.has(local_slot):
		targets[local_slot]["speed"] = speed_value


func get_car_position(slot: int) -> Vector3:
	if car_nodes.has(slot):
		return car_nodes[slot].root.position
	return Vector3.ZERO


func get_ball_position() -> Vector3:
	if ball_node != null:
		return ball_node.position
	return Vector3.ZERO
