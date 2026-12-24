extends Node
## Hauptsteuerung: Menü, Lobby, Spielstart, Host-Simulation, Client-Vorhersage,
## HUD und Ergebnisablauf. Der Host ist autoritativ; Clients senden Eingaben.

const Cfg = preload("res://src/config.gd")
const Net = preload("res://src/net/net.gd")
const Lobby = preload("res://src/net/lobby.gd")
const GameSim = preload("res://src/sim/game_sim.gd")
const PhysicsMatch = preload("res://src/sim/physics_match.gd")
const CarSim = preload("res://src/sim/car_sim.gd")
const BotAI = preload("res://src/sim/bot_ai.gd")
const TrainingSim = preload("res://src/sim/training_sim.gd")
const PhysicsTraining = preload("res://src/sim/physics_training.gd")
const World = preload("res://src/game/world.gd")
const MenuUI = preload("res://src/ui/menu_ui.gd")
const LobbyUI = preload("res://src/ui/lobby_ui.gd")
const Hud = preload("res://src/ui/hud.gd")

enum Screen { MENU, LOBBY, GAME }

var screen := Screen.MENU
var settings := {
	"cam_dist": 2.9, "cam_height": 1.15, "cam_fov": 82.0,
	"sfx_volume": 0.8, "master_volume": 0.9,
}
var player_name := "Spieler"

var net: Node
var menu_ui: Control
var lobby_ui: Control
var game_layer: CanvasLayer
var world: Node3D
var hud: CanvasLayer

var sim = null
var roster: Array = []
var my_slot := 0
var team_size := 1
var is_host := false

var latest_snap: Dictionary = {}
var snap_time_ms := 0
var pred_car = null
var paused := false
var results_shown := false

var session := "net"          # "net" | "bots" | "training"
var bots: Dictionary = {}     # slot -> BotAI (nur Offline-Bots)
var training = null           # TrainingSim (nur Training)
var psim = null               # PhysicsMatch (Host/Offline-Matches)
var bot_team_size := 1
var bot_difficulty := 1
var training_mode := "free"

var tick_count := 0
var snapshot_accum := 0.0
var pending_events: Array = []
var last_cd_int := -1


func _ready() -> void:
	_setup_input()
	_load_settings()

	net = Net.new()
	net.name = "Net"
	add_child(net)
	_connect_net()

	game_layer = CanvasLayer.new()
	game_layer.layer = 1
	add_child(game_layer)

	hud = Hud.new()
	hud.layer = 2
	add_child(hud)
	hud.visible = false
	hud.rematch_requested.connect(_on_rematch_requested)
	hud.back_to_lobby_requested.connect(_on_back_to_lobby_requested)
	hud.leave_requested.connect(_on_leave_game)
	hud.resume_requested.connect(_on_resume_requested)

	var ui_layer := CanvasLayer.new()
	ui_layer.layer = 5
	add_child(ui_layer)

	menu_ui = MenuUI.new()
	menu_ui.settings = settings
	ui_layer.add_child(menu_ui)
	menu_ui.host_requested.connect(_on_host_requested)
	menu_ui.join_requested.connect(_on_join_requested)
	menu_ui.bots_requested.connect(_on_bots_requested)
	menu_ui.training_requested.connect(_on_training_requested)
	menu_ui.settings_changed.connect(_on_settings_changed)
	menu_ui.quit_requested.connect(func(): get_tree().quit())

	lobby_ui = LobbyUI.new()
	lobby_ui.visible = false
	ui_layer.add_child(lobby_ui)
	lobby_ui.ready_toggled.connect(func(v: bool): net.client_set_ready(v))
	lobby_ui.switch_team_requested.connect(_on_switch_team)
	lobby_ui.start_requested.connect(_on_start_requested)
	lobby_ui.kick_requested.connect(_on_kick_requested)
	lobby_ui.leave_requested.connect(_on_lobby_leave)
	lobby_ui.format_changed.connect(_on_format_changed)

	_show_menu()


func _connect_net() -> void:
	net.lobby_state_changed.connect(_on_lobby_state_changed)
	net.join_result.connect(_on_join_result)
	net.match_start.connect(_on_match_start)
	net.snapshot_received.connect(_on_snapshot_received)
	net.returned_to_lobby.connect(_on_returned_to_lobby)
	net.connection_failed.connect(_on_connection_problem)
	net.connection_lost.connect(_on_connection_problem)
	net.kicked.connect(_on_connection_problem)
	net.roster_changed.connect(_on_roster_changed)
	net.slot_abandoned.connect(_on_slot_abandoned)
	net.slot_reconnected.connect(_on_slot_reconnected)


# ------------------------------------------------------------------ Eingabe

func _add_key_action(action: String, keycode: int) -> void:
	if not InputMap.has_action(action):
		InputMap.add_action(action, 0.2)
	var ev := InputEventKey.new()
	ev.physical_keycode = keycode
	InputMap.action_add_event(action, ev)


func _add_joy_button(action: String, button: int) -> void:
	if not InputMap.has_action(action):
		InputMap.add_action(action, 0.2)
	var ev := InputEventJoypadButton.new()
	ev.button_index = button
	InputMap.action_add_event(action, ev)


func _add_joy_axis(action: String, axis: int, value: float) -> void:
	if not InputMap.has_action(action):
		InputMap.add_action(action, 0.2)
	var ev := InputEventJoypadMotion.new()
	ev.axis = axis
	ev.axis_value = value
	InputMap.action_add_event(action, ev)


func _setup_input() -> void:
	_add_key_action("move_forward", KEY_W)
	_add_key_action("move_back", KEY_S)
	_add_key_action("steer_left", KEY_A)
	_add_key_action("steer_right", KEY_D)
	_add_key_action("jump", KEY_SPACE)
	_add_key_action("boost", KEY_SHIFT)
	_add_key_action("drift", KEY_CTRL)
	_add_key_action("air_roll_left", KEY_Q)
	_add_key_action("air_roll_right", KEY_E)
	_add_key_action("ballcam", KEY_C)
	_add_key_action("scoreboard", KEY_TAB)
	_add_key_action("menu", KEY_ESCAPE)
	_add_key_action("reset_ball", KEY_R)
	_add_key_action("reset_car", KEY_T)
	# Gamepad (Xbox-kompatibel)
	_add_joy_button("jump", JOY_BUTTON_A)
	_add_joy_button("boost", JOY_BUTTON_B)
	_add_joy_button("drift", JOY_BUTTON_X)
	_add_joy_button("ballcam", JOY_BUTTON_Y)
	_add_joy_button("air_roll_left", JOY_BUTTON_LEFT_SHOULDER)
	_add_joy_button("air_roll_right", JOY_BUTTON_RIGHT_SHOULDER)
	_add_joy_button("scoreboard", JOY_BUTTON_BACK)
	_add_joy_button("menu", JOY_BUTTON_START)
	_add_joy_axis("move_forward", JOY_AXIS_TRIGGER_RIGHT, 1.0)
	_add_joy_axis("move_back", JOY_AXIS_TRIGGER_LEFT, 1.0)
	_add_joy_axis("steer_left", JOY_AXIS_LEFT_X, -1.0)
	_add_joy_axis("steer_right", JOY_AXIS_LEFT_X, 1.0)


func _neutral_input() -> Dictionary:
	return {"throttle": 0.0, "steer": 0.0, "jump": false, "boost": false, "drift": false, "air_roll": 0.0}


func _sample_input() -> Dictionary:
	var throttle := Input.get_action_strength("move_forward") - Input.get_action_strength("move_back")
	var steer := Input.get_action_strength("steer_right") - Input.get_action_strength("steer_left")
	var air := Input.get_action_strength("air_roll_right") - Input.get_action_strength("air_roll_left")
	var jump := Input.is_action_pressed("jump")
	var boost := Input.is_action_pressed("boost")
	var drift := Input.is_action_pressed("drift")
	# Direkter Gamepad-Fallback (Xbox-Layout), falls ein Controller nicht
	# über die InputMap-Aktionen gemeldet wird.
	for id in Input.get_connected_joypads():
		var rt := Input.get_joy_axis(id, JOY_AXIS_TRIGGER_RIGHT)
		var lt := Input.get_joy_axis(id, JOY_AXIS_TRIGGER_LEFT)
		if rt > 0.05 or lt > 0.05:
			throttle = maxf(throttle, rt - lt)
		var sx := Input.get_joy_axis(id, JOY_AXIS_LEFT_X)
		if absf(sx) > 0.18 and absf(sx) > absf(steer):
			steer = sx
		if Input.is_joy_button_pressed(id, JOY_BUTTON_LEFT_SHOULDER):
			air = minf(air, -1.0)
		if Input.is_joy_button_pressed(id, JOY_BUTTON_RIGHT_SHOULDER):
			air = maxf(air, 1.0)
		if Input.is_joy_button_pressed(id, JOY_BUTTON_A):
			jump = true
		if Input.is_joy_button_pressed(id, JOY_BUTTON_B):
			boost = true
		if Input.is_joy_button_pressed(id, JOY_BUTTON_X):
			drift = true
	return {
		"throttle": clampf(throttle, -1.0, 1.0),
		"steer": clampf(steer, -1.0, 1.0),
		"jump": jump,
		"boost": boost,
		"drift": drift,
		"air_roll": clampf(air, -1.0, 1.0),
	}


# ------------------------------------------------------------------ Einstellungen

func _load_settings() -> void:
	var cfg := ConfigFile.new()
	var err := cfg.load("user://blechfussball.cfg")
	if err != OK:
		return
	for k in settings.keys():
		if cfg.has_section_key("settings", k):
			settings[k] = float(cfg.get_value("settings", k))


func _save_settings() -> void:
	var cfg := ConfigFile.new()
	for k in settings:
		cfg.set_value("settings", k, settings[k])
	cfg.save("user://blechfussball.cfg")


func _on_settings_changed(s: Dictionary) -> void:
	settings = s
	_save_settings()
	if world != null:
		world.settings = settings
		world._apply_audio_settings()


# ------------------------------------------------------------------ Bildschirme

func _free_game() -> void:
	if world != null:
		world.queue_free()
		world = null
	if psim != null:
		psim.queue_free()
		psim = null
	if training != null and training is Node:
		training.queue_free()
	sim = null
	training = null
	bots.clear()
	pred_car = null
	latest_snap = {}
	results_shown = false
	paused = false
	pending_events.clear()
	if hud != null:
		hud.visible = false
		hud.hide_results()
		hud.set_paused_visible(false)


func _show_menu() -> void:
	screen = Screen.MENU
	_free_game()
	menu_ui.visible = true
	menu_ui.set_player_name(player_name)
	menu_ui.set_status("")
	lobby_ui.visible = false
	menu_ui.call_deferred("grab_default_focus")


func _show_lobby(state: Dictionary) -> void:
	screen = Screen.LOBBY
	_free_game()
	menu_ui.visible = false
	lobby_ui.visible = true
	var pid := 1 if is_host else int(net.my_peer_id)
	lobby_ui.refresh(state, pid, is_host)
	lobby_ui.call_deferred("grab_default_focus")


func _on_host_requested(pname: String, fmt: int, port: int, pwd: String) -> void:
	player_name = pname
	is_host = true
	var err: String = net.host_game(pname, fmt, port, pwd)
	if err != "":
		is_host = false
		menu_ui.set_status(err)
		return
	_show_lobby(net.lobby.to_state())


func _on_join_requested(pname: String, address: String, port: int, pwd: String) -> void:
	player_name = pname
	is_host = false
	var err: String = net.join_game(pname, address, port, pwd)
	if err != "":
		menu_ui.set_status(err)
		return
	menu_ui.set_status("Verbinde mit %s:%d …" % [address, port])


func _on_bots_requested(fmt: int, difficulty: int) -> void:
	player_name = menu_ui.get_player_name()
	is_host = false
	_start_local_match(clampi(fmt, 1, 4), clampi(difficulty, 0, 2))


func _on_training_requested(mode: String) -> void:
	player_name = menu_ui.get_player_name()
	is_host = false
	_start_training(mode)


func _start_local_match(ts: int, difficulty: int) -> void:
	bot_team_size = ts
	bot_difficulty = difficulty
	var total := ts * 2
	var roster_local: Array = []
	roster_local.append({"slot": 0, "name": player_name, "team": "blue"})
	var blue_bot := 0
	var orange_bot := 0
	for slot in range(1, total):
		var team := "blue" if slot < ts else "orange"
		var nm := ""
		if team == "blue":
			blue_bot += 1
			nm = "Bot Blau %d" % blue_bot
		else:
			orange_bot += 1
			nm = "Bot Orange %d" % orange_bot
		roster_local.append({"slot": slot, "name": nm, "team": team})
	_begin_session(roster_local, 0, ts)
	session = "bots"
	psim = PhysicsMatch.new()
	psim.name = "PhysicsMatch"
	add_child(psim)
	var names: Array = []
	names.resize(total)
	for info in roster_local:
		names[int(info.slot)] = str(info.name)
	psim.setup(ts, names)
	psim.start()
	sim = psim
	bots.clear()
	for info in roster_local:
		var s := int(info.slot)
		if s == 0:
			continue
		var b = BotAI.new()
		b.setup(s, Cfg.TEAM_BLUE if str(info.team) == "blue" else Cfg.TEAM_ORANGE, difficulty)
		bots[s] = b


func _start_training(mode: String) -> void:
	training_mode = mode
	var roster_local: Array = [{"slot": 0, "name": player_name, "team": "blue"}]
	_begin_session(roster_local, 0, 1)
	session = "training"
	sim = null
	pred_car = null
	var pt = PhysicsTraining.new()
	pt.name = "PhysicsTraining"
	add_child(pt)
	pt.setup_training(mode)
	training = pt


func _on_lobby_state_changed(state: Dictionary) -> void:
	if net.in_match:
		return
	if screen == Screen.LOBBY:
		var pid := 1 if is_host else int(net.my_peer_id)
		lobby_ui.refresh(state, pid, is_host)
	elif not is_host:
		_show_lobby(state)


func _on_join_result(ok: bool, reason: String, _rejoin: bool) -> void:
	if ok:
		return
	net.close()
	is_host = false
	_show_menu()
	menu_ui.set_status(reason)


func _on_connection_problem(reason: String) -> void:
	is_host = false
	_show_menu()
	menu_ui.set_status(reason)


func _on_start_requested() -> void:
	if not is_host:
		return
	var err: String = net.host_start_match()
	if err != "":
		lobby_ui.set_status(err)


func _on_kick_requested(pid: int) -> void:
	if not is_host:
		return
	var err: String = net.host_kick(pid)
	if err != "":
		lobby_ui.set_status(err)


func _on_switch_team() -> void:
	if is_host:
		net.host_switch_team()
	else:
		net.client_switch_team()


func _on_format_changed(fmt: int) -> void:
	if not is_host:
		return
	var err: String = net.host_set_format(fmt)
	if err != "":
		lobby_ui.set_status(err)


func _on_lobby_leave() -> void:
	if is_host:
		net.close()
	else:
		net.client_leave()
	is_host = false
	_show_menu()


# ------------------------------------------------------------------ Match

func _on_match_start(roster_data: Array, slot: int, _rejoin: bool) -> void:
	_start_game(roster_data, slot)


func _start_game(roster_data: Array, slot: int) -> void:
	var ts := int(roster_data.size() / 2)
	_begin_session(roster_data, slot, ts)
	session = "net"
	if is_host:
		psim = PhysicsMatch.new()
		psim.name = "PhysicsMatch"
		add_child(psim)
		var names: Array = []
		names.resize(roster.size())
		for info in roster:
			names[int(info.slot)] = str(info.name)
		psim.setup(team_size, names)
		psim.start()
		sim = psim
	else:
		sim = null
		pred_car = null


func _begin_session(roster_data: Array, slot: int, p_team_size: int) -> void:
	_free_game()
	roster = roster_data.duplicate(true)
	my_slot = slot
	team_size = p_team_size
	screen = Screen.GAME
	menu_ui.visible = false
	lobby_ui.visible = false
	results_shown = false
	paused = false
	tick_count = 0
	snapshot_accum = 0.0
	latest_snap = {}
	pending_events.clear()
	last_cd_int = -1
	snap_time_ms = 0

	world = World.new()
	world.name = "World"
	game_layer.add_child(world)
	world.setup(roster, my_slot, settings)

	hud.visible = true
	hud.setup(roster, my_slot)
	hud.roster = roster


func _on_snapshot_received(snap: Dictionary) -> void:
	latest_snap = snap
	snap_time_ms = Time.get_ticks_msec()
	if is_host:
		return
	if snap.has("ev"):
		var evs: Array = snap.ev
		if not evs.is_empty():
			_handle_events(evs)
	_reconcile(snap)


func _on_roster_changed(roster_data: Array) -> void:
	roster = roster_data.duplicate(true)
	if world != null:
		world.update_roster(roster)
	if hud != null:
		hud.roster = roster
	if is_host and sim != null:
		for info in roster:
			var s := int(info.slot)
			if s >= 0 and s < sim.names.size():
				sim.names[s] = str(info.name)


func _on_slot_abandoned(slot: int) -> void:
	if not is_host or sim == null:
		return
	if slot >= 0 and slot < sim.cars.size():
		var car = sim.cars[slot]
		car.active = false
		car.respawn_timer = 0.0
		if car is RigidBody3D:
			car.freeze = true
			car.linear_velocity = Vector3.ZERO
			car.angular_velocity = Vector3.ZERO
		else:
			car.vel = Vector3.ZERO


func _on_slot_reconnected(slot: int) -> void:
	if not is_host or sim == null:
		return
	if slot >= 0 and slot < sim.cars.size():
		var car = sim.cars[slot]
		car.active = true
		car.respawn_timer = 0.0
		if car is RigidBody3D:
			car.freeze = false


func _on_returned_to_lobby(state: Dictionary) -> void:
	_show_lobby(state)


func _on_rematch_requested() -> void:
	if session == "bots":
		_start_local_match(bot_team_size, bot_difficulty)
		return
	if not is_host:
		return
	var err: String = net.host_start_match()
	if err != "":
		hud.results_note.text = err


func _on_back_to_lobby_requested() -> void:
	if session != "net":
		_show_menu()
		return
	if is_host:
		net.host_return_to_lobby()


func _on_resume_requested() -> void:
	paused = false
	hud.set_paused_visible(false)


func _on_leave_game() -> void:
	if session == "net":
		if is_host:
			net.close()
		else:
			net.client_leave()
	is_host = false
	_show_menu()


# ------------------------------------------------------------------ Tick

func _physics_process(dt: float) -> void:
	if screen != Screen.GAME or world == null:
		return
	if Input.is_action_just_pressed("ballcam") and not results_shown:
		world.ballcam = not world.ballcam
	if Input.is_action_just_pressed("menu") and not results_shown:
		paused = not paused
		hud.set_paused_visible(paused)
	elif paused and Input.is_action_just_pressed("ui_cancel"):
		paused = false
		hud.set_paused_visible(false)
	var show_sb := Input.is_action_pressed("scoreboard") and not results_shown
	var inp := _sample_input() if (not paused and not results_shown) else _neutral_input()
	if session == "training":
		_training_tick(dt, inp)
	elif session == "bots":
		_local_bots_tick(dt, inp, show_sb)
	elif is_host:
		_host_tick(dt, inp, show_sb)
	else:
		_client_tick(dt, inp, show_sb)


func _process(dt: float) -> void:
	if screen == Screen.GAME and world != null:
		world.update_render(dt)


func _host_tick(dt: float, inp: Dictionary, show_sb: bool) -> void:
	tick_count += 1
	var inputs: Dictionary = net.host_take_inputs(tick_count)
	inputs[my_slot] = inp
	var events: Array = sim.step(dt, inputs)
	if not events.is_empty():
		_handle_events(events)
		for e in events:
			var t := str(e.get("type", ""))
			if t == "goal" or t == "go" or t == "overtime" or t == "end" or t == "demolition" or t == "pickup" or t == "hit" or t == "jump":
				pending_events.append(e)
	if sim.state == Cfg.STATE_COUNTDOWN:
		var n := int(ceil(sim.countdown))
		if n != last_cd_int and n > 0:
			last_cd_int = n
			world.play_sound("beep")
	else:
		last_cd_int = -1

	world.apply_host_state(sim)
	world.set_local_speed(sim.cars[my_slot].speed())

	snapshot_accum += dt
	if snapshot_accum >= 1.0 / Cfg.SNAPSHOT_RATE:
		snapshot_accum = 0.0
		var snap: Dictionary = sim.to_snapshot()
		snap["stats"] = sim.stats
		if not pending_events.is_empty():
			snap["ev"] = pending_events.duplicate(true)
			pending_events.clear()
		net.host_broadcast_snapshot(snap)

	hud.refresh({
		"state": sim.state,
		"time_left": sim.time_left,
		"overtime": sim.overtime,
		"countdown": sim.countdown,
		"goal_pause": sim.goal_pause,
		"score_blue": int(sim.score[0]),
		"score_orange": int(sim.score[1]),
		"boost": sim.cars[my_slot].boost,
		"speed": sim.cars[my_slot].speed(),
		"supersonic": sim.cars[my_slot].supersonic,
		"ballcam": world.ballcam,
		"ping": 0,
		"connected": true,
		"stats": sim.stats,
		"show_scoreboard": show_sb,
	})

	if sim.state == Cfg.STATE_ENDED and not results_shown:
		results_shown = true
		hud.show_results(int(sim.winner), int(sim.score[0]), int(sim.score[1]), sim.stats, roster, true, "")


func _local_bots_tick(dt: float, inp: Dictionary, show_sb: bool) -> void:
	tick_count += 1
	var inputs: Dictionary = {my_slot: inp}
	for slot in bots:
		if int(slot) < sim.cars.size():
			inputs[int(slot)] = bots[slot].think(dt, sim, sim.cars[int(slot)])
	var events: Array = sim.step(dt, inputs)
	if not events.is_empty():
		_handle_events(events)
	if sim.state == Cfg.STATE_COUNTDOWN:
		var n := int(ceil(sim.countdown))
		if n != last_cd_int and n > 0:
			last_cd_int = n
			world.play_sound("beep")
	else:
		last_cd_int = -1

	world.apply_host_state(sim)
	world.set_local_speed(sim.cars[my_slot].speed())
	hud.refresh({
		"state": sim.state,
		"time_left": sim.time_left,
		"overtime": sim.overtime,
		"countdown": sim.countdown,
		"goal_pause": sim.goal_pause,
		"score_blue": int(sim.score[0]),
		"score_orange": int(sim.score[1]),
		"boost": sim.cars[my_slot].boost,
		"speed": sim.cars[my_slot].speed(),
		"supersonic": sim.cars[my_slot].supersonic,
		"ballcam": world.ballcam,
		"ping": 0,
		"connected": true,
		"stats": sim.stats,
		"show_scoreboard": show_sb,
		"mode_label": "GEGEN BOTS",
	})
	if sim.state == Cfg.STATE_ENDED and not results_shown:
		results_shown = true
		hud.show_results(int(sim.winner), int(sim.score[0]), int(sim.score[1]), sim.stats, roster, true, "Lokales Match gegen Bots")


func _training_tick(dt: float, inp: Dictionary) -> void:
	if training == null:
		return
	if not paused and not results_shown:
		if Input.is_action_just_pressed("reset_ball"):
			training.new_ball()
		if Input.is_action_just_pressed("reset_car"):
			training.reset_car()
	var events: Array = training.step(dt, inp)
	if not events.is_empty():
		_handle_events(events)
	world.apply_host_state(training)
	world.set_local_speed(training.car.speed())
	hud.refresh({
		"training": true,
		"training_title": training.mode_title(),
		"training_goals": training.goals,
		"training_attempts": training.attempts,
		"training_streak": training.streak,
		"training_best": training.best_streak,
		"boost": training.car.boost,
		"speed": training.car.speed(),
		"supersonic": training.car.supersonic,
		"ballcam": world.ballcam,
		"ping": 0,
		"connected": true,
		"show_scoreboard": false,
	})


func _client_tick(dt: float, inp: Dictionary, show_sb: bool) -> void:
	net.client_send_input(inp)
	var snap: Dictionary = latest_snap
	if snap.is_empty():
		return
	var age := float(Time.get_ticks_msec() - snap_time_ms) / 1000.0
	var state := str(snap.get("st", ""))
	if state == Cfg.STATE_COUNTDOWN:
		var n := int(ceil(float(snap.get("cd", 0.0))))
		if n != last_cd_int and n > 0:
			last_cd_int = n
			world.play_sound("beep")
	else:
		last_cd_int = -1

	if pred_car != null:
		if state == Cfg.STATE_PLAYING and not paused and not results_shown:
			if pred_car.respawn_timer > 0.0:
				pred_car.respawn_timer = maxf(0.0, pred_car.respawn_timer - dt)
			else:
				var ev: Array = []
				pred_car.step(dt, inp, ev)
				_clamp_pred(pred_car)
		elif snap.has("c") and my_slot < snap.c.size():
			var c: Array = snap.c[my_slot]
			pred_car.pos = Vector3(c[0], c[1], c[2])
			pred_car.vel = Vector3(c[3], c[4], c[5])
			pred_car.yaw = float(c[6])
			pred_car.boost = float(c[7])
			pred_car.on_ground = (int(c[8]) & 1) != 0
			pred_car.supersonic = (int(c[8]) & 2) != 0
			pred_car.boosting = (int(c[8]) & 4) != 0
			pred_car.respawn_timer = float(c[9])

	var local_pred := {}
	if pred_car != null:
		local_pred = {
			"pos": pred_car.pos, "vel": pred_car.vel, "yaw": pred_car.yaw, "boost": pred_car.boost,
			"on_ground": pred_car.on_ground, "supersonic": pred_car.supersonic, "boosting": pred_car.boosting,
			"active": pred_car.active, "respawn": pred_car.respawn_timer,
			"pitch": pred_car.pitch, "roll": pred_car.roll,
		}
	world.apply_snapshot(snap, local_pred)
	if pred_car != null:
		world.set_local_speed(pred_car.speed())

	var my_boost := 0.0
	var my_speed := 0.0
	var my_super := false
	if pred_car != null:
		my_boost = pred_car.boost
		my_speed = pred_car.speed()
		my_super = pred_car.supersonic
	elif snap.has("c") and my_slot < snap.c.size():
		var mc: Array = snap.c[my_slot]
		my_boost = float(mc[7])
		my_speed = Vector3(float(mc[3]), float(mc[4]), float(mc[5])).length()
		my_super = (int(mc[8]) & 2) != 0

	hud.refresh({
		"state": state,
		"time_left": float(snap.get("tl", 0.0)),
		"overtime": bool(snap.get("ov", false)),
		"countdown": float(snap.get("cd", 0.0)),
		"goal_pause": float(snap.get("gp", 0.0)),
		"score_blue": int(snap.get("sb", 0)),
		"score_orange": int(snap.get("so", 0)),
		"boost": my_boost,
		"speed": my_speed,
		"supersonic": my_super,
		"ballcam": world.ballcam,
		"ping": int(net.ping_ms),
		"connected": age < 1.5,
		"stats": snap.get("stats", []),
		"show_scoreboard": show_sb,
	})

	if state == Cfg.STATE_ENDED and not results_shown:
		results_shown = true
		hud.show_results(int(snap.get("win", 0)), int(snap.get("sb", 0)), int(snap.get("so", 0)), snap.get("stats", []), roster, false, "")


func _reconcile(snap: Dictionary) -> void:
	if pred_car == null:
		return
	if not snap.has("c") or my_slot >= snap.c.size():
		return
	if str(snap.get("st", "")) != Cfg.STATE_PLAYING:
		return
	var c: Array = snap.c[my_slot]
	var spos := Vector3(c[0], c[1], c[2])
	var svel := Vector3(c[3], c[4], c[5])
	var syaw := float(c[6])
	var sboost := float(c[7])
	var flags := int(c[8])
	var srespawn := float(c[9])
	if srespawn > 0.0 or (flags & 8) == 0:
		pred_car.pos = spos
		pred_car.vel = svel
		pred_car.yaw = syaw
		pred_car.boost = sboost
		pred_car.respawn_timer = srespawn
		return
	var err: float = pred_car.pos.distance_to(spos)
	if err > 3.0 or absf(pred_car.boost - sboost) > 30.0:
		pred_car.pos = spos
		pred_car.vel = svel
		pred_car.yaw = syaw
		pred_car.boost = sboost
		pred_car.on_ground = (flags & 1) != 0
	else:
		pred_car.pos = pred_car.pos.lerp(spos, 0.2)
		pred_car.vel = pred_car.vel.lerp(svel, 0.25)
		pred_car.yaw = lerp_angle(pred_car.yaw, syaw, 0.2)
		pred_car.boost = lerpf(pred_car.boost, sboost, 0.3)


func _clamp_pred(car) -> void:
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


# ------------------------------------------------------------------ Ereignisse

func _handle_events(events: Array) -> void:
	if world == null or hud == null:
		return
	for e in events:
		var t := str(e.get("type", ""))
		match t:
			"goal":
				var team := int(e.get("team", 0))
				var tname := "BLAU" if team == Cfg.TEAM_BLUE else "ORANGE"
				var txt := "TOR FÜR %s!" % tname
				if bool(e.get("own_goal", false)):
					txt = "EIGENTOR – TOR FÜR %s!" % tname
				elif str(e.get("name", "")) != "":
					txt += "  (%s)" % str(e.name)
				hud.show_banner(txt, 2.6)
				world.play_sound("goal")
			"go":
				world.play_sound("go")
			"overtime":
				hud.show_banner("VERLÄNGERUNG – GOLDEN GOAL", 3.0)
				world.play_sound("beep")
			"end":
				hud.show_banner("SPIELENDE", 2.0)
				world.play_sound("go", 0.8)
			"jump":
				world.play_sound("jump", 1.25 if bool(e.get("double", false)) else 1.0)
			"hit":
				var strength := float(e.get("strength", 0.0))
				world.play_sound("hit", clampf(1.25 - strength * 0.02, 0.55, 1.3))
			"pickup":
				world.play_sound("pickup", 1.0 if bool(e.get("big", false)) else 1.25)
			"demolition":
				world.play_sound("demo")
			"miss":
				hud.show_banner("VERFEHLT – nächster Ball", 1.2)
			_:
				pass
