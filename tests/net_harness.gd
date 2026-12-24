extends Node
## Zwei-Prozess-Integrationstest für die Netzwerkschicht.
## Aufruf (aus Projektordner):
##   godot --headless --path . res://tests/net_harness.tscn -- host 17777 4
##   godot --headless --path . res://tests/net_harness.tscn -- client 17777 4

const Cfg = preload("res://src/config.gd")
const Net = preload("res://src/net/net.gd")
const GameSim = preload("res://src/sim/game_sim.gd")
const CarSim = preload("res://src/sim/car_sim.gd")

var mode := ""
var port := 17777
var run_seconds := 4.0
var timeout_seconds := 30.0

var net: Node
var sim = null
var pred = null
var phase := "start"
var elapsed := 0.0
var game_elapsed := 0.0
var snapshots := 0
var inputs_sent := 0
var tick := 0
var snap_accum := 0.0
var last_snap: Dictionary = {}
var last_lobby: Dictionary = {}
var client_slot := -1
var ready_sent := false
var finished := false
var got_playing := false
var ping_seen := 0


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() >= 1:
		mode = str(args[0])
	if args.size() >= 2:
		port = int(args[1])
	if args.size() >= 3:
		run_seconds = float(args[2])
	net = Net.new()
	net.name = "Net"
	add_child(net)
	net.lobby_state_changed.connect(_on_lobby)
	net.match_start.connect(_on_match_start)
	net.snapshot_received.connect(_on_snapshot)
	net.ping_changed.connect(func(ms: int): ping_seen = ms)
	net.connection_failed.connect(func(r: String): _fail("connection_failed: " + r))
	net.connection_lost.connect(func(r: String):
		if phase != "done":
			_fail("connection_lost: " + r)
	)
	if mode == "host":
		var err: String = net.host_game("HostTest", 1, port, "")
		if err != "":
			_fail("host_game: " + err)
			return
		phase = "lobby"
	elif mode == "client":
		var err2: String = net.join_game("ClientTest", "127.0.0.1", port, "")
		if err2 != "":
			_fail("join_game: " + err2)
			return
		phase = "lobby"
	else:
		_fail("unbekannter Modus (host|client)")


func _physics_process(delta: float) -> void:
	if finished:
		return
	elapsed += delta
	if elapsed > timeout_seconds:
		_fail("Timeout in Phase " + phase)
		return
	if mode == "host":
		_host_step(delta)
	elif mode == "client":
		_client_step(delta)


func _host_step(delta: float) -> void:
	if phase == "lobby":
		if net.lobby != null and net.lobby.players.size() == 2 and net.lobby.can_start():
			var err: String = net.host_start_match()
			if err != "":
				_fail("host_start_match: " + err)
				return
			sim = GameSim.new()
			sim.setup(1, ["HostTest", "ClientTest"])
			sim.start()
			phase = "game"
			game_elapsed = 0.0
			tick = 0
			snap_accum = 0.0
	elif phase == "game":
		game_elapsed += delta
		tick += 1
		var inputs: Dictionary = net.host_take_inputs(tick)
		inputs[0] = {"throttle": 1.0}
		sim.step(delta, inputs)
		snap_accum += delta
		if snap_accum >= 1.0 / Cfg.SNAPSHOT_RATE:
			snap_accum = 0.0
			var snap: Dictionary = sim.to_snapshot()
			snap["stats"] = sim.stats
			net.host_broadcast_snapshot(snap)
		if game_elapsed >= run_seconds:
			var car1 = sim.cars[1]
			var moved: float = absf(car1.pos.x - 18.0)
			var ball_moved: float = sim.ball.pos.length()
			if moved > 3.0 and ball_moved > 0.5:
				_ok("host: Client-Auto %.2f m bewegt, Ball %.2f m, Zustand=%s, Stand=%s" % [moved, ball_moved, sim.state, str(sim.score)])
			else:
				_fail("host: keine ausreichende Bewegung (car=%.2f, ball=%.2f)" % [moved, ball_moved])


func _client_step(delta: float) -> void:
	if phase == "lobby":
		if not ready_sent and last_lobby.get("players", []).size() == 2:
			ready_sent = true
			net.client_set_ready(true)
	elif phase == "game":
		game_elapsed += delta
		inputs_sent += 1
		net.client_send_input({"throttle": 1.0})
		if pred != null:
			pred.step(delta, {"throttle": 1.0}, [])
		if game_elapsed >= run_seconds:
			var ok := snapshots > 30 and got_playing and not last_snap.is_empty()
			var car_moved := false
			if last_snap.has("c") and last_snap.c.size() >= 2:
				var c: Array = last_snap.c[1]
				car_moved = absf(float(c[0]) - 18.0) > 3.0
			if ok and car_moved:
				_ok("client: snapshots=%d, inputs=%d, ping=%d ms, slot=%d" % [snapshots, inputs_sent, ping_seen, client_slot])
			else:
				_fail("client: snapshots=%d playing=%s car_moved=%s" % [snapshots, str(got_playing), str(car_moved)])


func _on_lobby(state: Dictionary) -> void:
	last_lobby = state


func _on_match_start(roster: Array, slot: int, _rejoin: bool) -> void:
	if mode != "client":
		return
	client_slot = slot
	pred = CarSim.new()
	pred.slot = slot
	pred.team = Cfg.TEAM_BLUE if slot < 1 else Cfg.TEAM_ORANGE
	var kt: Dictionary = GameSim.kickoff_transform(1, slot)
	pred.reset(kt.pos, float(kt.yaw))
	phase = "game"
	game_elapsed = 0.0


func _on_snapshot(snap: Dictionary) -> void:
	snapshots += 1
	last_snap = snap
	if str(snap.get("st", "")) == "playing":
		got_playing = true


func _ok(msg: String) -> void:
	print("HARNESS_OK ", msg)
	finished = true
	phase = "done"
	get_tree().quit(0)


func _fail(msg: String) -> void:
	print("HARNESS_FAIL ", msg)
	finished = true
	phase = "done"
	get_tree().quit(1)
