extends CanvasLayer
## HUD: Spielstand, Zeit, Boost, Geschwindigkeit, Countdown, Torbanner,
## Spielerliste, Statistiken, Trainingsanzeige, Pause- und Ergebnisanzeige.

const Cfg = preload("res://src/config.gd")
const UiTheme = preload("res://src/ui/ui_theme.gd")

signal rematch_requested
signal back_to_lobby_requested
signal leave_requested
signal resume_requested

var root: Control
var top_center: CenterContainer
var score_blue_lbl: Label
var score_orange_lbl: Label
var timer_lbl: Label
var training_panel: PanelContainer
var training_title: Label
var training_stats: Label
var training_hint: Label
var boost_bar: ProgressBar
var boost_lbl: Label
var speed_lbl: Label
var center_lbl: Label
var banner_lbl: Label
var banner_time := 0.0
var info_lbl: Label
var help_lbl: Label
var help_timer := 10.0
var scoreboard_panel: PanelContainer
var scoreboard_lbl: Label
var pause_panel: PanelContainer
var resume_btn: Button
var results_panel: PanelContainer
var results_title: Label
var results_score: Label
var results_stats: Label
var results_host_box: HBoxContainer
var results_client_lbl: Label
var results_note: Label
var rematch_btn: Button
var res_leave_btn: Button

var roster: Array = []
var local_slot := 0
var last_st: Dictionary = {}
var results_visible := false
var paused := false


func _mk_label(text: String, size: int, color: Color = Color(1, 1, 1)) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


func _ready() -> void:
	root = Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.theme = UiTheme.build_theme()
	add_child(root)

	# --- Oben: Spielstand und Zeit ---
	top_center = CenterContainer.new()
	top_center.set_anchors_preset(Control.PRESET_TOP_WIDE)
	top_center.offset_top = 12
	top_center.offset_bottom = 92
	top_center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(top_center)
	var top_row := HBoxContainer.new()
	top_row.add_theme_constant_override("separation", 10)
	top_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	top_center.add_child(top_row)
	var blue_panel := PanelContainer.new()
	blue_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	blue_panel.add_theme_stylebox_override("panel", UiTheme.stylebox(Color(0.08, 0.22, 0.55, 0.92), Color(0.35, 0.62, 1.0), 2, 10, 18))
	top_row.add_child(blue_panel)
	score_blue_lbl = _mk_label("0", 44, Color(0.75, 0.88, 1.0))
	blue_panel.add_child(score_blue_lbl)
	var time_panel := PanelContainer.new()
	time_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	time_panel.add_theme_stylebox_override("panel", UiTheme.stylebox(Color(0.04, 0.07, 0.15, 0.92), Color(0.3, 0.42, 0.65), 2, 10, 18))
	top_row.add_child(time_panel)
	timer_lbl = _mk_label("5:00", 40, Color(0.96, 0.98, 1.0))
	time_panel.add_child(timer_lbl)
	var orange_panel := PanelContainer.new()
	orange_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	orange_panel.add_theme_stylebox_override("panel", UiTheme.stylebox(Color(0.45, 0.2, 0.05, 0.92), Color(1.0, 0.55, 0.2), 2, 10, 18))
	top_row.add_child(orange_panel)
	score_orange_lbl = _mk_label("0", 44, Color(1.0, 0.86, 0.65))
	orange_panel.add_child(score_orange_lbl)

	# --- Trainingsanzeige (oben) ---
	var tr_center := CenterContainer.new()
	tr_center.set_anchors_preset(Control.PRESET_TOP_WIDE)
	tr_center.offset_top = 12
	tr_center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(tr_center)
	training_panel = PanelContainer.new()
	training_panel.visible = false
	training_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	training_panel.add_theme_stylebox_override("panel", UiTheme.stylebox(Color(0.06, 0.10, 0.21, 0.94), Color(1.0, 0.72, 0.3, 0.85), 2, 12, 18))
	tr_center.add_child(training_panel)
	var tv := VBoxContainer.new()
	tv.add_theme_constant_override("separation", 2)
	tv.mouse_filter = Control.MOUSE_FILTER_IGNORE
	training_panel.add_child(tv)
	training_title = _mk_label("TRAINING", 26, Color(1.0, 0.78, 0.4))
	training_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	tv.add_child(training_title)
	training_stats = _mk_label("", 20, Color(0.94, 0.97, 1.0))
	training_stats.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	tv.add_child(training_stats)
	training_hint = _mk_label("R – Ball neu   ·   T – Fahrzeug zurücksetzen   ·   Esc – Menü", 14, Color(0.68, 0.75, 0.88))
	training_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	tv.add_child(training_hint)

	# --- Mitte: Countdown / Torbanner ---
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(center)
	var cv := VBoxContainer.new()
	cv.alignment = BoxContainer.ALIGNMENT_CENTER
	cv.mouse_filter = Control.MOUSE_FILTER_IGNORE
	center.add_child(cv)
	center_lbl = _mk_label("", 120, Color(1, 1, 1))
	center_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	center_lbl.add_theme_color_override("font_outline_color", Color(0.05, 0.1, 0.25, 0.9))
	center_lbl.add_theme_constant_override("outline_size", 12)
	cv.add_child(center_lbl)
	banner_lbl = _mk_label("", 44, Color(1.0, 0.9, 0.55))
	banner_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	banner_lbl.add_theme_color_override("font_outline_color", Color(0.03, 0.06, 0.14, 0.95))
	banner_lbl.add_theme_constant_override("outline_size", 10)
	banner_lbl.visible = false
	cv.add_child(banner_lbl)

	# --- Unten links: Info + Hilfe ---
	var bottom_margin := MarginContainer.new()
	bottom_margin.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	bottom_margin.offset_top = -160
	bottom_margin.offset_bottom = -14
	bottom_margin.offset_left = 18
	bottom_margin.offset_right = -18
	bottom_margin.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(bottom_margin)
	var bottom_row := HBoxContainer.new()
	bottom_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bottom_margin.add_child(bottom_row)
	var left_col := VBoxContainer.new()
	left_col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	left_col.alignment = BoxContainer.ALIGNMENT_END
	left_col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bottom_row.add_child(left_col)
	info_lbl = _mk_label("", 16, Color(0.75, 0.82, 0.95))
	left_col.add_child(info_lbl)
	help_lbl = _mk_label("W/S Gas/Bremse · A/D Lenken · Leertaste Sprung/Flip · Shift Boost · Strg Powerslide · C Ballkamera · Tab Statistik · Esc Menü", 14, Color(0.65, 0.72, 0.85))
	left_col.add_child(help_lbl)

	# --- Unten rechts: Boost + Geschwindigkeit ---
	var right_col := VBoxContainer.new()
	right_col.alignment = BoxContainer.ALIGNMENT_END
	right_col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	right_col.custom_minimum_size = Vector2(280, 0)
	bottom_row.add_child(right_col)
	boost_lbl = _mk_label("Boost 33", 18, Color(1.0, 0.8, 0.4))
	boost_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	right_col.add_child(boost_lbl)
	boost_bar = ProgressBar.new()
	boost_bar.min_value = 0.0
	boost_bar.max_value = 100.0
	boost_bar.value = 33.0
	boost_bar.show_percentage = false
	boost_bar.custom_minimum_size = Vector2(280, 18)
	boost_bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	right_col.add_child(boost_bar)
	speed_lbl = _mk_label("0 km/h", 18, Color(0.9, 0.95, 1.0))
	speed_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	right_col.add_child(speed_lbl)

	# --- Spielerliste (Tab) ---
	scoreboard_panel = PanelContainer.new()
	scoreboard_panel.set_anchors_preset(Control.PRESET_TOP_LEFT)
	scoreboard_panel.position = Vector2(16, 110)
	scoreboard_panel.visible = false
	scoreboard_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	scoreboard_panel.add_theme_stylebox_override("panel", UiTheme.stylebox(Color(0.05, 0.09, 0.19, 0.92), Color(0.25, 0.4, 0.65, 0.8), 1, 10, 14))
	root.add_child(scoreboard_panel)
	scoreboard_lbl = _mk_label("", 16, Color(0.92, 0.96, 1.0))
	scoreboard_lbl.mouse_filter = Control.MOUSE_FILTER_IGNORE
	scoreboard_panel.add_child(scoreboard_lbl)

	# --- Pause ---
	var pause_center := CenterContainer.new()
	pause_center.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.add_child(pause_center)
	pause_panel = PanelContainer.new()
	pause_panel.visible = false
	pause_panel.custom_minimum_size = Vector2(380, 0)
	pause_center.add_child(pause_panel)
	var pv := VBoxContainer.new()
	pv.add_theme_constant_override("separation", 10)
	pause_panel.add_child(pv)
	var ptitle := _mk_label("SPIELMENÜ", 28, Color(1, 1, 1))
	ptitle.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	pv.add_child(ptitle)
	resume_btn = Button.new()
	resume_btn.text = "Weiter"
	resume_btn.pressed.connect(func(): resume_requested.emit())
	pv.add_child(resume_btn)
	var pause_leave_btn := Button.new()
	pause_leave_btn.text = "Spiel verlassen"
	pause_leave_btn.pressed.connect(func(): leave_requested.emit())
	pv.add_child(pause_leave_btn)
	var pnote := _mk_label("Online läuft das Spiel auf dem Host weiter.", 14, Color(0.7, 0.75, 0.85))
	pnote.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	pv.add_child(pnote)

	# --- Ergebnis ---
	var res_center := CenterContainer.new()
	res_center.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.add_child(res_center)
	results_panel = PanelContainer.new()
	results_panel.visible = false
	results_panel.custom_minimum_size = Vector2(640, 0)
	res_center.add_child(results_panel)
	var rv := VBoxContainer.new()
	rv.add_theme_constant_override("separation", 10)
	results_panel.add_child(rv)
	results_title = _mk_label("", 40, Color(1.0, 0.92, 0.55))
	results_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	rv.add_child(results_title)
	results_score = _mk_label("", 28, Color(1, 1, 1))
	results_score.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	rv.add_child(results_score)
	results_stats = _mk_label("", 17, Color(0.88, 0.93, 1.0))
	rv.add_child(results_stats)
	results_host_box = HBoxContainer.new()
	results_host_box.alignment = BoxContainer.ALIGNMENT_CENTER
	results_host_box.add_theme_constant_override("separation", 12)
	rv.add_child(results_host_box)
	rematch_btn = Button.new()
	rematch_btn.text = "Revanche"
	rematch_btn.pressed.connect(func(): rematch_requested.emit())
	results_host_box.add_child(rematch_btn)
	var lobby_btn := Button.new()
	lobby_btn.text = "Zurück zur Lobby"
	lobby_btn.pressed.connect(func(): back_to_lobby_requested.emit())
	results_host_box.add_child(lobby_btn)
	results_client_lbl = _mk_label("Warte auf den Host (Revanche oder Lobby) …", 18, Color(0.8, 0.86, 0.95))
	results_client_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	rv.add_child(results_client_lbl)
	results_note = _mk_label("", 15, Color(1.0, 0.75, 0.55))
	results_note.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	results_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	rv.add_child(results_note)
	res_leave_btn = Button.new()
	res_leave_btn.text = "Verlassen"
	res_leave_btn.pressed.connect(func(): leave_requested.emit())
	rv.add_child(res_leave_btn)


func setup(roster_data: Array, slot: int) -> void:
	roster = roster_data.duplicate(true)
	local_slot = slot
	results_panel.visible = false
	results_visible = false
	pause_panel.visible = false
	paused = false
	banner_lbl.visible = false
	banner_time = 0.0
	help_timer = 10.0
	scoreboard_panel.visible = false


func set_paused_visible(value: bool) -> void:
	paused = value
	pause_panel.visible = value and not results_visible
	if pause_panel.visible and resume_btn != null:
		resume_btn.grab_focus()


func show_banner(text: String, duration: float = 2.5) -> void:
	banner_lbl.text = text
	banner_lbl.visible = true
	banner_time = duration


func show_results(winner: int, score_blue: int, score_orange: int, stats: Array, roster_data: Array, is_host: bool, note: String = "") -> void:
	results_visible = true
	results_panel.visible = true
	pause_panel.visible = false
	var wname := "BLAU" if winner == Cfg.TEAM_BLUE else "ORANGE"
	results_title.text = "%s GEWINNT!" % wname
	results_score.text = "Blau %d : %d Orange" % [score_blue, score_orange]
	var lines: Array = []
	for info in roster_data:
		var slot := int(info.slot)
		var s: Dictionary = {}
		if slot >= 0 and slot < stats.size():
			s = stats[slot]
		var own := int(s.get("own_goals", 0))
		var line := "%s (%s):  %d Tore · %d Schüsse" % [str(info.name), "Blau" if str(info.team) == "blue" else "Orange", int(s.get("goals", 0)), int(s.get("shots", 0))]
		if own > 0:
			line += " · %d Eigentore" % own
		lines.append(line)
	results_stats.text = "\n".join(lines)
	results_host_box.visible = is_host
	results_client_lbl.visible = not is_host
	results_note.text = note
	if is_host and rematch_btn != null:
		rematch_btn.grab_focus()
	elif res_leave_btn != null:
		res_leave_btn.grab_focus()


func hide_results() -> void:
	results_visible = false
	results_panel.visible = false


func refresh(st: Dictionary) -> void:
	last_st = st
	var is_training := bool(st.get("training", false))
	top_center.visible = not is_training
	training_panel.visible = is_training

	if is_training:
		training_title.text = str(st.get("training_title", "TRAINING"))
		training_stats.text = "Tore: %d   ·   Versuche: %d   ·   Serie: %d   ·   Beste Serie: %d" % [
			int(st.get("training_goals", 0)), int(st.get("training_attempts", 0)),
			int(st.get("training_streak", 0)), int(st.get("training_best", 0)),
		]
	else:
		score_blue_lbl.text = str(int(st.get("score_blue", 0)))
		score_orange_lbl.text = str(int(st.get("score_orange", 0)))
		var tl := float(st.get("time_left", 0.0))
		if bool(st.get("overtime", false)):
			timer_lbl.text = "VERLÄNGERUNG"
		else:
			var secs := int(ceil(maxf(tl, 0.0)))
			timer_lbl.text = "%d:%02d" % [int(secs / 60.0), secs % 60]

	var boost := float(st.get("boost", 0.0))
	boost_bar.value = boost
	boost_lbl.text = "Boost %d" % int(boost)
	var sp := float(st.get("speed", 0.0))
	var supersonic_txt := " · ÜBERSCHALL" if bool(st.get("supersonic", false)) else ""
	speed_lbl.text = "%d km/h%s" % [int(sp * 3.6), supersonic_txt]

	var state := str(st.get("state", ""))
	if is_training:
		center_lbl.text = ""
	elif state == "countdown":
		var cd := float(st.get("countdown", 0.0))
		center_lbl.text = str(int(ceil(cd))) if cd > 0.0 else "LOS!"
		center_lbl.add_theme_color_override("font_color", Color(1.0, 0.95, 0.6))
	elif state == "goal_pause":
		center_lbl.text = "TOR!"
		center_lbl.add_theme_color_override("font_color", Color(1.0, 0.85, 0.35))
	elif state == "playing":
		center_lbl.text = ""
	elif state == "ended":
		center_lbl.text = "ENDE"
		center_lbl.add_theme_color_override("font_color", Color(0.9, 0.95, 1.0))
	else:
		center_lbl.text = ""

	var ping := int(st.get("ping", 0))
	var cam_txt := "an" if bool(st.get("ballcam", false)) else "aus"
	var conn_txt := "" if bool(st.get("connected", true)) else " · VERBINDUNG GESTÖRT"
	var mode_txt := str(st.get("mode_label", ""))
	if is_training:
		info_lbl.text = "Ballkamera: %s" % cam_txt
	elif mode_txt != "":
		info_lbl.text = "%s · Ballkamera: %s%s" % [mode_txt, cam_txt, conn_txt]
	else:
		info_lbl.text = "Ping: %d ms · Ballkamera: %s%s" % [ping, cam_txt, conn_txt]

	if not is_training and help_timer > 0.0 and not results_visible:
		help_lbl.visible = true
		help_lbl.modulate.a = clampf(help_timer, 0.0, 1.0)
	else:
		help_lbl.visible = false

	# Spielerliste / Statistiken
	var show_sb := bool(st.get("show_scoreboard", false)) and not results_visible and not is_training
	scoreboard_panel.visible = show_sb
	if show_sb:
		var stats: Array = st.get("stats", [])
		var lines2: Array = ["BLECHFUSSBALL  ·  %s" % ("VERLÄNGERUNG" if bool(st.get("overtime", false)) else "Standard"), ""]
		for i in range(roster.size()):
			var info: Dictionary = roster[i]
			var slot := int(info.slot)
			var s: Dictionary = {}
			if slot >= 0 and slot < stats.size():
				s = stats[slot]
			var mark := "  <" if slot == local_slot else ""
			lines2.append("%-14s %-7s Tore %d  Schüsse %d%s" % [str(info.name), "Blau" if str(info.team) == "blue" else "Orange", int(s.get("goals", 0)), int(s.get("shots", 0)), mark])
		scoreboard_lbl.text = "\n".join(lines2)


func _process(delta: float) -> void:
	if banner_time > 0.0:
		banner_time -= delta
		banner_lbl.visible = banner_time > 0.0
	if help_timer > 0.0:
		help_timer -= delta
		if help_timer <= 0.0:
			help_lbl.visible = false
