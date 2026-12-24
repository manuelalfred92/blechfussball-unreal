extends Node
## Smoke-Test: baut 3D-Welt, HUD, Lobby-UI und Hauptmenü ohne Fenster auf und
## prüft, dass alle Aufbau- und Aktualisierungsfunktionen fehlerfrei laufen.
## Aufruf: godot --headless --path blechfussball res://tests/smoke_ui_world.tscn

const Cfg = preload("res://src/config.gd")
const World = preload("res://src/game/world.gd")
const Hud = preload("res://src/ui/hud.gd")
const LobbyUI = preload("res://src/ui/lobby_ui.gd")
const MenuUI = preload("res://src/ui/menu_ui.gd")
const GameSim = preload("res://src/sim/game_sim.gd")
const Lobby = preload("res://src/net/lobby.gd")


func _ready() -> void:
	var roster := [
		{"slot": 0, "name": "Host", "team": "blue"},
		{"slot": 1, "name": "Gast", "team": "orange"},
	]
	var settings := {
		"cam_dist": 7.5, "cam_height": 3.2, "cam_fov": 75.0,
		"sfx_volume": 0.8, "master_volume": 0.9,
	}
	var world = World.new()
	add_child(world)
	world.setup(roster, 0, settings)

	var gs = GameSim.new()
	gs.setup(1, ["Host", "Gast"])
	gs.start()
	for i in range(200):
		gs.step(1.0 / 60.0, {0: {"throttle": 1.0}})
	world.apply_host_state(gs)
	world.update_render(0.016)
	world.apply_snapshot(gs.to_snapshot(), {
		"pos": gs.cars[0].pos, "vel": gs.cars[0].vel, "yaw": gs.cars[0].yaw, "boost": 33.0,
		"on_ground": true, "supersonic": false, "boosting": false, "active": true, "respawn": 0.0,
	})
	world.update_render(0.016)
	world.update_roster([
		{"slot": 0, "name": "Neu", "team": "blue"},
		{"slot": 1, "name": "Gast", "team": "orange"},
	])
	world.play_sound("beep")
	world.set_local_speed(15.0)
	world.update_render(0.016)
	world.ballcam = true
	world.update_render(0.016)

	var hud = Hud.new()
	add_child(hud)
	hud.setup(roster, 0)
	hud.refresh({
		"state": "countdown", "countdown": 2.4, "time_left": 300.0, "overtime": false,
		"score_blue": 0, "score_orange": 0, "boost": 33.0, "speed": 10.0, "supersonic": false,
		"ballcam": false, "ping": 5, "connected": true, "stats": gs.stats, "show_scoreboard": true,
	})
	hud.refresh({
		"state": "playing", "countdown": 0.0, "time_left": 0.0, "overtime": true,
		"score_blue": 2, "score_orange": 2, "boost": 80.0, "speed": 40.0, "supersonic": true,
		"ballcam": true, "ping": 25, "connected": true, "stats": gs.stats, "show_scoreboard": false,
		"mode_label": "GEGEN BOTS",
	})
	hud.refresh({
		"training": true, "training_title": "SCHUSSTRAINING",
		"training_goals": 3, "training_attempts": 5, "training_streak": 2, "training_best": 3,
		"boost": 60.0, "speed": 12.0, "supersonic": false, "ballcam": false, "ping": 0, "connected": true,
	})
	hud.show_banner("TOR FÜR BLAU!", 2.0)
	hud.show_results(0, 2, 1, gs.stats, roster, true, "")
	hud.hide_results()
	hud.set_paused_visible(true)
	hud.set_paused_visible(false)

	var lobby_ui = LobbyUI.new()
	add_child(lobby_ui)
	var lb = Lobby.new()
	lb.format = 2
	lb.add_host("Host")
	lb.add_player(2, "Gast")
	lobby_ui.refresh(lb.to_state(), 1, true)
	lobby_ui.refresh(lb.to_state(), 2, false)
	lobby_ui.grab_default_focus()

	var menu_ui = MenuUI.new()
	menu_ui.settings = settings
	add_child(menu_ui)
	menu_ui.grab_default_focus()
	menu_ui.set_status("Test")
	menu_ui._on_bots_pressed()
	menu_ui._on_training_pressed()
	menu_ui._open_overlay(menu_ui.controls_overlay, menu_ui.controls_close_btn)
	menu_ui._close_overlays()
	menu_ui._open_overlay(menu_ui.settings_overlay, menu_ui.settings_close_btn)
	menu_ui._close_overlays()

	print("SMOKE_OK world/hud/lobby/menu")
	get_tree().quit(0)
