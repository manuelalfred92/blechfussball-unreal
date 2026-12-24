extends Node
## Netzwerkschicht: ENet-Listen-Server (Host) und direkte Clients.
## Der Host ist autoritativ; Clients senden nur Eingaben und erhalten Snapshots.
## Kein dedizierter Server, kein Matchmaking, keine externen Dienste.

const Cfg = preload("res://src/config.gd")
const Lobby = preload("res://src/net/lobby.gd")
const GameSim = preload("res://src/sim/game_sim.gd")

signal lobby_state_changed(state: Dictionary)
signal join_result(ok: bool, reason: String, rejoin: bool)
signal match_start(roster: Array, my_slot: int, rejoin: bool)
signal snapshot_received(snap: Dictionary)
signal returned_to_lobby(state: Dictionary)
signal connection_failed(reason: String)
signal connection_lost(reason: String)
signal kicked(reason: String)
signal roster_changed(roster: Array)
signal slot_abandoned(slot: int)
signal slot_reconnected(slot: int)
signal ping_changed(ms: int)

var is_host := false
var peer: ENetMultiplayerPeer = null
var lobby: Lobby = null
var my_name := ""
var my_peer_id := 0
var my_slot := -1
var in_match := false
var roster: Array = []
var last_snapshot: Dictionary = {}
var ping_ms := 0
var host_password := ""

var _join_password := ""
var _reserved: Dictionary = {}
var _peer_to_slot: Dictionary = {}
var _slot_to_peer: Dictionary = {}
var _host_inputs: Dictionary = {}
var _host_tick := 0
var _ping_timer := 0.0
var _connected := false


func _ready() -> void:
	multiplayer.peer_disconnected.connect(_on_peer_disconnected)
	multiplayer.connected_to_server.connect(_on_connected_to_server)
	multiplayer.connection_failed.connect(_on_connection_failed)
	multiplayer.server_disconnected.connect(_on_server_disconnected)


func _process(delta: float) -> void:
	if is_host and in_match and not _reserved.is_empty():
		for slot in _reserved.keys():
			var res: Dictionary = _reserved[slot]
			res.grace = float(res.grace) - delta
			if res.grace <= 0.0:
				_reserved.erase(slot)
				_abandon_slot(int(slot))
	if not is_host and _connected:
		_ping_timer -= delta
		if _ping_timer <= 0.0:
			_ping_timer = 1.0
			if _can_rpc():
				rpc_id(1, "c_ping", Time.get_ticks_msec())


# ------------------------------------------------------------------ Verbindung

func _can_rpc() -> bool:
	if peer == null:
		return false
	if multiplayer.multiplayer_peer == null:
		return false
	return peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED


func close() -> void:
	if peer != null:
		peer.close()
	peer = null
	if multiplayer.multiplayer_peer != null:
		multiplayer.multiplayer_peer = null
	is_host = false
	lobby = null
	in_match = false
	_connected = false
	my_peer_id = 0
	my_slot = -1
	roster = []
	last_snapshot = {}
	_reserved.clear()
	_peer_to_slot.clear()
	_slot_to_peer.clear()
	_host_inputs.clear()
	host_password = ""
	_join_password = ""
	ping_ms = 0


func host_game(pname: String, fmt: int, port: int, pwd: String) -> String:
	close()
	var clean := Lobby.sanitize_name(pname)
	if clean == "":
		return "Bitte einen gültigen Spielernamen angeben (1–20 Zeichen)."
	if fmt < 1 or fmt > 4:
		return "Ungültiges Format."
	if port < 1024 or port > 65535:
		return "Ungültiger Port (1024–65535)."
	var p := ENetMultiplayerPeer.new()
	var err := p.create_server(port, Cfg.MAX_CLIENTS)
	if err != OK:
		return "Port %d konnte nicht geöffnet werden (Fehler %d). Läuft evtl. bereits ein Spiel?" % [port, err]
	peer = p
	multiplayer.multiplayer_peer = p
	is_host = true
	_connected = true
	my_peer_id = 1
	my_name = clean
	host_password = pwd
	lobby = Lobby.new()
	lobby.format = fmt
	lobby.password = pwd
	lobby.add_host(clean)
	in_match = false
	_ping_timer = 0.0
	lobby_state_changed.emit(lobby.to_state())
	return ""


func join_game(pname: String, address: String, port: int, pwd: String) -> String:
	close()
	var clean := Lobby.sanitize_name(pname)
	if clean == "":
		return "Bitte einen gültigen Spielernamen angeben (1–20 Zeichen)."
	address = address.strip_edges()
	if address == "":
		return "Bitte IP-Adresse oder Hostnamen angeben."
	if port < 1 or port > 65535:
		return "Ungültiger Port."
	var p := ENetMultiplayerPeer.new()
	var err := p.create_client(address, port)
	if err != OK:
		return "Verbindung konnte nicht gestartet werden (Fehler %d)." % err
	peer = p
	multiplayer.multiplayer_peer = p
	is_host = false
	my_name = clean
	_join_password = pwd
	_connected = false
	return ""


func client_leave() -> void:
	if not is_host and _can_rpc():
		rpc_id(1, "c_leave_lobby")
	close()


# ------------------------------------------------------------------ Host-Aktionen

func host_switch_team() -> void:
	if not is_host or lobby == null or in_match:
		return
	if lobby.switch_team(1):
		_broadcast_lobby()


func host_set_format(fmt: int) -> String:
	if not is_host or lobby == null:
		return "Nur der Host kann das Format ändern."
	if in_match:
		return "Das Format kann nur in der Lobby geändert werden."
	var res: Dictionary = lobby.set_format(fmt)
	if not res.ok:
		return str(res.reason)
	_broadcast_lobby()
	return ""


func host_kick(pid: int) -> String:
	if not is_host or lobby == null:
		return "Nur der Host kann Spieler entfernen."
	if pid == 1 or not lobby.players.has(pid):
		return "Spieler nicht gefunden."
	lobby.remove_player(pid)
	if _can_rpc():
		rpc_id(pid, "s_kicked", "Du wurdest vom Host aus der Lobby entfernt.")
		peer.disconnect_peer(pid)
	_broadcast_lobby()
	return ""


func host_start_match() -> String:
	if not is_host or lobby == null:
		return "Nur der Host kann das Match starten."
	if not lobby.can_start():
		return "Start erst möglich, wenn alle Plätze besetzt und alle Clients bereit sind."
	in_match = true
	_peer_to_slot.clear()
	_slot_to_peer.clear()
	_reserved.clear()
	_host_inputs.clear()
	var slots: Dictionary = lobby.slot_assignment()
	for pid in slots:
		var s := int(slots[pid])
		_peer_to_slot[pid] = s
		_slot_to_peer[s] = pid
	roster = lobby.roster()
	my_slot = int(slots.get(1, 0))
	last_snapshot = {}
	if _can_rpc():
		for pid in slots:
			if pid == 1:
				continue
			var s2 := int(slots[pid])
			rpc_id(pid, "s_match_start", roster, s2, false)
	match_start.emit(roster, my_slot, false)
	return ""


func host_return_to_lobby() -> void:
	if not is_host or lobby == null:
		return
	in_match = false
	_reserved.clear()
	_host_inputs.clear()
	_peer_to_slot.clear()
	_slot_to_peer.clear()
	for pid in lobby.players:
		if pid != 1:
			lobby.players[pid].ready = false
	var st: Dictionary = lobby.to_state()
	if _can_rpc() and multiplayer.get_peers().size() > 0:
		rpc("s_return_lobby", st)
	returned_to_lobby.emit(st)
	lobby_state_changed.emit(st)


func host_broadcast_snapshot(snap: Dictionary) -> void:
	last_snapshot = snap
	if _can_rpc() and multiplayer.get_peers().size() > 0:
		rpc("s_snapshot", snap)


func host_take_inputs(tick: int) -> Dictionary:
	_host_tick = tick
	var out: Dictionary = {}
	for slot in _host_inputs.keys():
		var e: Dictionary = _host_inputs[slot]
		if tick - int(e.tick) > 20:
			_host_inputs.erase(slot)
			continue
		out[int(slot)] = e.inp
	return out


func host_slot_for_peer(pid: int) -> int:
	return int(_peer_to_slot.get(pid, -1))


func _find_reserved_slot(clean: String) -> int:
	for slot in _reserved.keys():
		var res: Dictionary = _reserved[slot]
		if float(res.grace) > 0.0 and str(res.name).to_lower() == clean.to_lower():
			return int(slot)
	return -1


func _abandon_slot(slot: int) -> void:
	if slot < roster.size():
		roster[slot].name = "Getrennt"
	slot_abandoned.emit(slot)
	roster_changed.emit(roster)
	if _can_rpc() and multiplayer.get_peers().size() > 0:
		rpc("s_roster", roster)


func _broadcast_lobby() -> void:
	if not is_host or lobby == null:
		return
	var st: Dictionary = lobby.to_state()
	if _can_rpc() and multiplayer.get_peers().size() > 0:
		rpc("s_lobby_state", st)
	lobby_state_changed.emit(st)


# ------------------------------------------------------------------ Client -> Host

@rpc("any_peer", "call_remote", "reliable")
func c_join_request(version: int, pname: String, pwd: String) -> void:
	if not is_host or lobby == null:
		return
	var sender := multiplayer.get_remote_sender_id()
	if version != Cfg.PROTOCOL_VERSION:
		rpc_id(sender, "s_join_result", false, "Protokollversion passt nicht.", false)
		return
	var clean := Lobby.sanitize_name(pname)
	if clean == "":
		rpc_id(sender, "s_join_result", false, "Ungültiger Spielername.", false)
		return
	if host_password != "" and pwd != host_password:
		rpc_id(sender, "s_join_result", false, "Falsches Passwort.", false)
		return
	if in_match:
		var slot := _find_reserved_slot(clean)
		if slot < 0:
			rpc_id(sender, "s_join_result", false, "Ein Match läuft bereits. Beitritt nur für zuvor getrennte Spieler innerhalb von 30 s.", false)
			return
		_reserved.erase(slot)
		_peer_to_slot[sender] = slot
		_slot_to_peer[slot] = sender
		if slot < roster.size():
			roster[slot].name = clean
		if not lobby.players.has(sender):
			var team_name := "blue" if slot < lobby.format else "orange"
			var add_res: Dictionary = lobby.add_player(sender, clean)
			if add_res.ok:
				lobby.players[sender].team = team_name
				lobby.players[sender].ready = true
			else:
				lobby.players[sender] = {"name": clean, "team": team_name, "ready": true, "connected": true}
				lobby.order.append(sender)
		rpc_id(sender, "s_join_result", true, "", true)
		rpc_id(sender, "s_match_start", roster, slot, true)
		rpc_id(sender, "s_roster", roster)
		if not last_snapshot.is_empty():
			rpc_id(sender, "s_snapshot", last_snapshot)
		slot_reconnected.emit(slot)
		roster_changed.emit(roster)
		if _can_rpc() and multiplayer.get_peers().size() > 0:
			rpc("s_roster", roster)
		return
	var res: Dictionary = lobby.add_player(sender, clean)
	if not res.ok:
		rpc_id(sender, "s_join_result", false, str(res.reason), false)
		return
	rpc_id(sender, "s_join_result", true, "", false)
	_broadcast_lobby()


@rpc("any_peer", "call_remote", "reliable")
func c_set_ready(value: bool) -> void:
	if not is_host or lobby == null or in_match:
		return
	var sender := multiplayer.get_remote_sender_id()
	lobby.set_ready(sender, value)
	_broadcast_lobby()


@rpc("any_peer", "call_remote", "reliable")
func c_switch_team() -> void:
	if not is_host or lobby == null or in_match:
		return
	var sender := multiplayer.get_remote_sender_id()
	if lobby.switch_team(sender):
		_broadcast_lobby()


@rpc("any_peer", "call_remote", "reliable")
func c_leave_lobby() -> void:
	if not is_host or lobby == null:
		return
	var sender := multiplayer.get_remote_sender_id()
	lobby.remove_player(sender)
	if _can_rpc():
		peer.disconnect_peer(sender)
	_broadcast_lobby()


@rpc("any_peer", "call_remote", "unreliable_ordered")
func c_input(seq: int, inp: Dictionary) -> void:
	if not is_host or not in_match:
		return
	var sender := multiplayer.get_remote_sender_id()
	var slot := int(_peer_to_slot.get(sender, -1))
	if slot < 0:
		return
	_host_inputs[slot] = {"inp": GameSim.sanitize_input(inp), "tick": _host_tick}


@rpc("any_peer", "call_remote", "unreliable_ordered")
func c_ping(t: int) -> void:
	if not is_host:
		return
	var sender := multiplayer.get_remote_sender_id()
	rpc_id(sender, "s_pong", t)


# ------------------------------------------------------------------ Host -> Client

@rpc("authority", "call_remote", "reliable")
func s_join_result(ok: bool, reason: String, rejoin: bool) -> void:
	join_result.emit(ok, reason, rejoin)


@rpc("authority", "call_remote", "reliable")
func s_lobby_state(state: Dictionary) -> void:
	lobby_state_changed.emit(state)


@rpc("authority", "call_remote", "reliable")
func s_match_start(roster_data: Array, slot: int, rejoin: bool) -> void:
	in_match = true
	roster = roster_data
	my_slot = slot
	match_start.emit(roster, my_slot, rejoin)


@rpc("authority", "call_remote", "unreliable_ordered")
func s_snapshot(snap: Dictionary) -> void:
	last_snapshot = snap
	snapshot_received.emit(snap)


@rpc("authority", "call_remote", "reliable")
func s_roster(roster_data: Array) -> void:
	roster = roster_data
	roster_changed.emit(roster)


@rpc("authority", "call_remote", "reliable")
func s_return_lobby(state: Dictionary) -> void:
	in_match = false
	returned_to_lobby.emit(state)


@rpc("authority", "call_remote", "reliable")
func s_kicked(reason: String) -> void:
	kicked.emit(reason)


@rpc("authority", "call_remote", "unreliable_ordered")
func s_pong(t: int) -> void:
	ping_ms = Time.get_ticks_msec() - t
	ping_changed.emit(ping_ms)


# ------------------------------------------------------------------ Client-Aktionen

func client_send_input(inp: Dictionary) -> void:
	if is_host or not _connected or not in_match:
		return
	if _can_rpc():
		rpc_id(1, "c_input", Time.get_ticks_msec(), GameSim.sanitize_input(inp))


func client_set_ready(value: bool) -> void:
	if not is_host and _can_rpc():
		rpc_id(1, "c_set_ready", value)


func client_switch_team() -> void:
	if not is_host and _can_rpc():
		rpc_id(1, "c_switch_team")


# ------------------------------------------------------------------ Multiplayer-Signale

func _on_connected_to_server() -> void:
	_connected = true
	my_peer_id = multiplayer.get_unique_id()
	rpc_id(1, "c_join_request", Cfg.PROTOCOL_VERSION, my_name, _join_password)


func _on_connection_failed() -> void:
	close()
	connection_failed.emit("Verbindung fehlgeschlagen. Adresse, Port und Firewall des Hosts prüfen.")


func _on_server_disconnected() -> void:
	close()
	connection_lost.emit("Verbindung zum Host verloren.")


func _on_peer_disconnected(pid: int) -> void:
	if not is_host:
		return
	if in_match:
		var slot := int(_peer_to_slot.get(pid, -1))
		if lobby != null:
			lobby.remove_player(pid)
		if slot >= 0:
			_peer_to_slot.erase(pid)
			_slot_to_peer.erase(slot)
			var pname := ""
			if slot < roster.size():
				pname = str(roster[slot].name)
			_reserved[slot] = {"name": pname, "grace": Cfg.RECONNECT_GRACE}
			slot_abandoned.emit(slot)
			roster_changed.emit(roster)
			if _can_rpc() and multiplayer.get_peers().size() > 0:
				rpc("s_roster", roster)
	else:
		if lobby != null:
			lobby.remove_player(pid)
			_broadcast_lobby()
