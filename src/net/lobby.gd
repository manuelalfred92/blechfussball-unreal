extends RefCounted
## Lobby-Regeln (reine Logik, ohne Netzwerk), damit sie testbar sind.
## Formate: 1 = 1v1, 2 = 2v2, 3 = 3v3, 4 = 4v4.

const Cfg = preload("res://src/config.gd")

var format := 1
var host_id := 1
var password := ""
var players: Dictionary = {}   # peer_id -> {name, team, ready, connected}
var order: Array = []          # peer_ids in Beitrittsreihenfolge


static func sanitize_name(raw: String) -> String:
	var s := raw.strip_edges()
	var out := ""
	for i in range(s.length()):
		var c := s.unicode_at(i)
		if c >= 32 and c != 127:
			out += s.substr(i, 1)
	if out.length() > 20:
		out = out.substr(0, 20).strip_edges()
	return out


func capacity() -> int:
	return format * 2


func team_count(team: String) -> int:
	var n := 0
	for pid in players:
		if players[pid].team == team:
			n += 1
	return n


func has_space(team: String) -> bool:
	return team_count(team) < format


func add_host(pname: String) -> bool:
	var clean := sanitize_name(pname)
	if clean == "":
		return false
	players = {host_id: {"name": clean, "team": "blue", "ready": true, "connected": true}}
	order = [host_id]
	return true


func add_player(pid: int, pname: String) -> Dictionary:
	var clean := sanitize_name(pname)
	if clean == "":
		return {"ok": false, "reason": "Ungültiger Spielername."}
	if players.has(pid):
		return {"ok": false, "reason": "Spieler ist bereits in der Lobby."}
	if players.size() >= capacity():
		return {"ok": false, "reason": "Die Lobby ist voll."}
	for existing in players:
		if players[existing].name.to_lower() == clean.to_lower():
			return {"ok": false, "reason": "Dieser Name ist bereits vergeben."}
	var team := "blue"
	if team_count("blue") > team_count("orange") or (team_count("blue") == team_count("orange") and has_space("orange") and not has_space("blue")):
		team = "orange"
	if not has_space(team):
		team = "orange" if has_space("orange") else "blue"
	if not has_space(team):
		return {"ok": false, "reason": "Die Lobby ist voll."}
	players[pid] = {"name": clean, "team": team, "ready": false, "connected": true}
	order.append(pid)
	return {"ok": true, "reason": "", "team": team}


func remove_player(pid: int) -> void:
	if pid == host_id:
		return
	if players.has(pid):
		players.erase(pid)
		order.erase(pid)


func switch_team(pid: int) -> bool:
	if not players.has(pid):
		return false
	var p: Dictionary = players[pid]
	var target := "orange" if p.team == "blue" else "blue"
	if not has_space(target):
		return false
	p.team = target
	p.ready = false
	return true


func set_ready(pid: int, value: bool) -> void:
	if players.has(pid) and pid != host_id:
		players[pid].ready = value


func set_format(new_format: int) -> Dictionary:
	if new_format < 1 or new_format > 4:
		return {"ok": false, "reason": "Ungültiges Format."}
	if players.size() > new_format * 2:
		return {"ok": false, "reason": "Zu viele Spieler für dieses Format. Bitte zuerst Spieler entfernen."}
	var blue := team_count("blue")
	var orange := team_count("orange")
	if blue > new_format or orange > new_format:
		return {"ok": false, "reason": "Zu viele Spieler in einem Team für dieses Format."}
	format = new_format
	for pid in players:
		if pid != host_id:
			players[pid].ready = false
	return {"ok": true, "reason": ""}


func can_start() -> bool:
	if players.size() != capacity():
		return false
	if team_count("blue") != format or team_count("orange") != format:
		return false
	for pid in players:
		if pid == host_id:
			continue
		if not players[pid].connected or not players[pid].ready:
			return false
	return true


func all_ready_or_host() -> bool:
	for pid in players:
		if pid == host_id:
			continue
		if not players[pid].ready:
			return false
	return true


func slot_assignment() -> Dictionary:
	## Ordnet jedem peer_id einen Spiel-Slot zu: Blau 0..n-1, Orange n..2n-1.
	var blue_ids: Array = []
	var orange_ids: Array = []
	for pid in order:
		if not players.has(pid):
			continue
		if players[pid].team == "blue":
			blue_ids.append(pid)
		else:
			orange_ids.append(pid)
	var result := {}
	for i in range(blue_ids.size()):
		result[blue_ids[i]] = i
	for i in range(orange_ids.size()):
		result[orange_ids[i]] = format + i
	return result


func roster() -> Array:
	## Liste für den Spielstart: [{slot, name, team}] sortiert nach Slot.
	var slots := slot_assignment()
	var out: Array = []
	for pid in slots:
		out.append({"slot": slots[pid], "name": players[pid].name, "team": players[pid].team})
	out.sort_custom(func(a, b): return a.slot < b.slot)
	return out


func to_state() -> Dictionary:
	var slot_map := slot_assignment()
	var list: Array = []
	for pid in order:
		if not players.has(pid):
			continue
		var p: Dictionary = players[pid]
		list.append({
			"id": pid,
			"name": p.name,
			"team": p.team,
			"ready": p.ready,
			"connected": p.connected,
			"is_host": pid == host_id,
			"slot": int(slot_map.get(pid, -1)),
		})
	return {
		"format": format,
		"host_id": host_id,
		"players": list,
		"capacity": capacity(),
		"can_start": can_start(),
		"blue": team_count("blue"),
		"orange": team_count("orange"),
	}
