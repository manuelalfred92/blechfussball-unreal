extends Node
## End-to-End-Test der echten Main-Szene in zwei Prozessen (Host + Client).
## Aufruf:
##   godot --headless --path . res://tests/main_flow.tscn -- host 17788
##   godot --headless --path . res://tests/main_flow.tscn -- client 17788

const Cfg = preload("res://src/config.gd")

var mode := ""
var port := 17788
var main: Node
var phase := "setup"
var elapsed := 0.0
var phase_time := 0.0
var play_time := 0.0
var finished := false

# Host-Marker
var goal_forced := false
var end_forced := false
var results_checked := false
# Client-Marker
var goal_seen := false
var results_seen := false
var car_moved_seen := false
var ready_sent := false


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() >= 1:
		mode = str(args[0])
	if args.size() >= 2:
		port = int(args[1])
	var scene: PackedScene = load("res://src/main.tscn")
	main = scene.instantiate()
	add_child(main)
	if mode == "host":
		main._on_host_requested("AutoHost", 1, port, "")
		phase = "wait_client"
	elif mode == "client":
		main._on_join_requested("AutoClient", "127.0.0.1", port, "")
		phase = "wait_lobby"
	else:
		_fail("unbekannter Modus")


func _physics_process(delta: float) -> void:
	if finished:
		return
	elapsed += delta
	phase_time += delta
	if elapsed > 60.0:
		_fail("Timeout in Phase " + phase)
		return
	if mode == "host":
		_host_step(delta)
	else:
		_client_step(delta)


func _host_step(delta: float) -> void:
	match phase:
		"wait_client":
			if main.screen == 1 and main.net.lobby != null and main.net.lobby.can_start():
				main._on_start_requested()
				if main.sim != null:
					Input.action_press("move_forward")
					phase = "game1"
					phase_time = 0.0
					play_time = 0.0
		"game1":
			if main.sim != null and main.sim.state == "playing":
				play_time += delta
			# Nach 2 Sekunden echtem Spiel ein Tor erzwingen
			if not goal_forced and play_time > 2.0 and main.sim != null and main.sim.state == "playing":
				if main.psim != null:
					main.psim.ball.global_position = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
					main.psim.ball.linear_velocity = Vector3(4.0, 0.0, 0.0)
				else:
					main.sim.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
					main.sim.ball.vel = Vector3(4.0, 0.0, 0.0)
				goal_forced = true
			# Nach der Torpause wieder im Spiel: reguläre Zeit auslaufen lassen
			if goal_forced and not end_forced and main.sim != null and main.sim.state == "playing" and int(main.sim.score[0]) == 1:
				main.sim.time_left = 0.01
				end_forced = true
			if end_forced and main.sim != null and main.sim.state == "ended":
				Input.action_release("move_forward")
				phase = "results1"
				phase_time = 0.0
		"results1":
			if not results_checked:
				results_checked = true
				if not main.results_shown or not main.hud.results_visible:
					_fail("host: Ergebnisbildschirm nicht sichtbar")
					return
				if int(main.sim.winner) != 0:
					_fail("host: falscher Sieger %d" % int(main.sim.winner))
					return
			if phase_time > 0.8:
				main.net.host_return_to_lobby()
				phase = "lobby2"
				phase_time = 0.0
		"lobby2":
			if phase_time > 0.3 and main.net.lobby != null and main.net.lobby.can_start():
				main._on_start_requested()
				if main.sim != null:
					phase = "game2"
					phase_time = 0.0
		"game2":
			if phase_time > 3.0:
				if main.sim == null:
					_fail("host: kein zweites Match gestartet")
					return
				_ok("host: Tor, Ergebnis, Lobby, Revanche – Zustand=%s" % main.sim.state)


func _client_step(delta: float) -> void:
	match phase:
		"wait_lobby":
			if main.screen == 1 and main.net.my_peer_id != 0:
				var st: Dictionary = main.lobby_ui.last_state
				if st.get("players", []).size() == 2 and not ready_sent:
					ready_sent = true
					main.net.client_set_ready(true)
			if main.screen == 2 and main.net.in_match:
				phase = "game1"
				phase_time = 0.0
				Input.action_press("move_forward")
		"game1":
			var snap: Dictionary = main.latest_snap
			if not snap.is_empty():
				if int(snap.get("sb", 0)) >= 1:
					goal_seen = true
				if snap.has("c") and snap.c.size() >= 2:
					var c: Array = snap.c[1]
					if absf(float(c[0]) - 18.0) > 2.0:
						car_moved_seen = true
			if main.results_shown and main.hud.results_visible:
				results_seen = true
				Input.action_release("move_forward")
				phase = "results1"
				phase_time = 0.0
		"results1":
			if not goal_seen or not results_seen:
				_fail("client: Tor/Ergebnis nicht gesehen (goal=%s, results=%s)" % [str(goal_seen), str(results_seen)])
				return
			if main.screen == 1:
				phase = "lobby2"
				phase_time = 0.0
				ready_sent = false
		"lobby2":
			if phase_time > 0.3 and main.screen == 1 and not ready_sent:
				var st2: Dictionary = main.lobby_ui.last_state
				if st2.get("players", []).size() == 2:
					ready_sent = true
					main.net.client_set_ready(true)
			if main.screen == 2:
				phase = "game2"
				phase_time = 0.0
				Input.action_press("move_forward")
		"game2":
			if phase_time > 1.2:
				if main.latest_snap.is_empty() or main.world == null:
					_fail("client: kein zweites Match empfangen")
					return
				_ok("client: Tor gesehen=%s, Auto bewegt=%s, Ergebnis=%s, Revanche-Zustand=%s" % [str(goal_seen), str(car_moved_seen), str(results_seen), str(main.latest_snap.get("st", ""))])


func _ok(msg: String) -> void:
	print("FLOW_OK ", msg)
	finished = true
	phase = "done"
	get_tree().quit(0)


func _fail(msg: String) -> void:
	print("FLOW_FAIL ", msg)
	finished = true
	phase = "done"
	get_tree().quit(1)
