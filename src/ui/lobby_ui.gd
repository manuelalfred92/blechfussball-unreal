extends Control
## Lobby-Oberfläche: zwei Teamspalten mit Plätzen passend zum Format,
## Bereitschaft, Teamwechsel, Start (nur Host), Kick (nur Host), Verlassen.

signal ready_toggled(value: bool)
signal switch_team_requested
signal start_requested
signal kick_requested(peer_id: int)
signal leave_requested
signal format_changed(fmt: int)

const UiTheme = preload("res://src/ui/ui_theme.gd")

var title_label: Label
var info_label: Label
var blue_rows: VBoxContainer
var orange_rows: VBoxContainer
var ready_btn: Button
var switch_btn: Button
var start_btn: Button
var leave_btn: Button
var format_row: HBoxContainer
var format_opt: OptionButton
var status_label: Label

var last_state: Dictionary = {}
var my_peer_id := 0
var is_host := false
var my_ready := false


func _ready() -> void:
	set_anchors_preset(Control.PRESET_FULL_RECT)
	theme = UiTheme.build_theme()
	add_child(UiTheme.make_background())

	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(center)

	var panel := PanelContainer.new()
	panel.custom_minimum_size = Vector2(1000, 0)
	center.add_child(panel)
	var margin := MarginContainer.new()
	margin.add_theme_constant_override("margin_left", 28)
	margin.add_theme_constant_override("margin_right", 28)
	margin.add_theme_constant_override("margin_top", 20)
	margin.add_theme_constant_override("margin_bottom", 20)
	panel.add_child(margin)

	var vbox := VBoxContainer.new()
	vbox.add_theme_constant_override("separation", 10)
	margin.add_child(vbox)

	title_label = Label.new()
	title_label.text = "LOBBY"
	title_label.add_theme_font_size_override("font_size", 40)
	title_label.add_theme_color_override("font_color", Color(1, 1, 1))
	title_label.add_theme_color_override("font_outline_color", Color(1.0, 0.47, 0.12, 0.85))
	title_label.add_theme_constant_override("outline_size", 8)
	title_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	vbox.add_child(title_label)

	info_label = Label.new()
	info_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	info_label.add_theme_color_override("font_color", UiTheme.MUTED)
	vbox.add_child(info_label)

	var teams := HBoxContainer.new()
	teams.add_theme_constant_override("separation", 18)
	vbox.add_child(teams)

	var blue_panel := PanelContainer.new()
	blue_panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	blue_panel.add_theme_stylebox_override("panel", UiTheme.card_style(UiTheme.BLUE))
	teams.add_child(blue_panel)
	var bv := VBoxContainer.new()
	bv.add_theme_constant_override("separation", 6)
	blue_panel.add_child(bv)
	var bhead := Label.new()
	bhead.text = "BLAU"
	bhead.add_theme_font_size_override("font_size", 26)
	bhead.add_theme_color_override("font_color", Color(0.5, 0.72, 1.0))
	bv.add_child(bhead)
	blue_rows = VBoxContainer.new()
	blue_rows.add_theme_constant_override("separation", 6)
	bv.add_child(blue_rows)

	var orange_panel := PanelContainer.new()
	orange_panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	orange_panel.add_theme_stylebox_override("panel", UiTheme.card_style(UiTheme.ORANGE))
	teams.add_child(orange_panel)
	var ov := VBoxContainer.new()
	ov.add_theme_constant_override("separation", 6)
	orange_panel.add_child(ov)
	var ohead := Label.new()
	ohead.text = "ORANGE"
	ohead.add_theme_font_size_override("font_size", 26)
	ohead.add_theme_color_override("font_color", Color(1.0, 0.65, 0.32))
	ov.add_child(ohead)
	orange_rows = VBoxContainer.new()
	orange_rows.add_theme_constant_override("separation", 6)
	ov.add_child(orange_rows)

	format_row = HBoxContainer.new()
	format_row.add_theme_constant_override("separation", 8)
	format_row.alignment = BoxContainer.ALIGNMENT_CENTER
	vbox.add_child(format_row)
	var flbl := Label.new()
	flbl.text = "Format (nur Host)"
	format_row.add_child(flbl)
	format_opt = OptionButton.new()
	format_opt.add_item("1v1 (2 Spieler)", 1)
	format_opt.add_item("2v2 (4 Spieler)", 2)
	format_opt.add_item("3v3 (6 Spieler)", 3)
	format_opt.add_item("4v4 (8 Spieler)", 4)
	format_opt.item_selected.connect(func(idx: int):
		format_changed.emit(format_opt.get_item_id(idx))
	)
	format_row.add_child(format_opt)

	var btn_row := HBoxContainer.new()
	btn_row.add_theme_constant_override("separation", 10)
	btn_row.alignment = BoxContainer.ALIGNMENT_CENTER
	vbox.add_child(btn_row)
	ready_btn = Button.new()
	ready_btn.text = "Bereit"
	ready_btn.custom_minimum_size = Vector2(170, 0)
	ready_btn.pressed.connect(func(): ready_toggled.emit(not my_ready))
	btn_row.add_child(ready_btn)
	switch_btn = Button.new()
	switch_btn.text = "Team wechseln"
	switch_btn.custom_minimum_size = Vector2(170, 0)
	switch_btn.pressed.connect(func(): switch_team_requested.emit())
	btn_row.add_child(switch_btn)
	start_btn = Button.new()
	start_btn.text = "Match starten"
	start_btn.custom_minimum_size = Vector2(170, 0)
	start_btn.pressed.connect(func(): start_requested.emit())
	btn_row.add_child(start_btn)
	leave_btn = Button.new()
	leave_btn.text = "Verlassen"
	leave_btn.custom_minimum_size = Vector2(140, 0)
	leave_btn.pressed.connect(func(): leave_requested.emit())
	btn_row.add_child(leave_btn)

	status_label = Label.new()
	status_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	status_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	status_label.add_theme_color_override("font_color", Color(1.0, 0.75, 0.55))
	vbox.add_child(status_label)

	var hint := Label.new()
	hint.text = "Beitritt nur über IP und Port des Hosts. Alle Plätze müssen mit Menschen besetzt und alle Clients bereit sein. Keine Bots."
	hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	hint.add_theme_color_override("font_color", Color(0.55, 0.63, 0.78))
	hint.add_theme_font_size_override("font_size", 14)
	hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	vbox.add_child(hint)


func set_status(text: String) -> void:
	status_label.text = text


func grab_default_focus() -> void:
	if not is_inside_tree() or not visible:
		return
	if is_host and not start_btn.disabled:
		start_btn.grab_focus()
	elif not is_host:
		ready_btn.grab_focus()
	else:
		leave_btn.grab_focus()


func _format_name(fmt: int) -> String:
	return "%dv%d" % [fmt, fmt]


func refresh(state: Dictionary, local_peer_id: int, local_is_host: bool) -> void:
	last_state = state
	my_peer_id = local_peer_id
	is_host = local_is_host
	var fmt := int(state.get("format", 1))
	title_label.text = "LOBBY – %s" % _format_name(fmt)
	info_label.text = "Blau %d/%d  ·  Orange %d/%d  ·  %d/%d Plätze belegt" % [
		int(state.get("blue", 0)), fmt, int(state.get("orange", 0)), fmt,
		int(state.get("blue", 0)) + int(state.get("orange", 0)), int(state.get("capacity", 2)),
	]
	var players: Array = state.get("players", [])
	my_ready = false
	for p in players:
		if int(p.id) == my_peer_id:
			my_ready = bool(p.ready)
	_fill_team(blue_rows, "blue", fmt, players)
	_fill_team(orange_rows, "orange", fmt, players)

	format_row.visible = is_host
	if is_host:
		format_opt.select(fmt - 1)
	format_opt.disabled = not is_host

	start_btn.visible = is_host
	start_btn.disabled = not bool(state.get("can_start", false))
	switch_btn.disabled = false
	ready_btn.visible = not is_host
	ready_btn.text = "Nicht bereit" if my_ready else "Bereit"
	status_label.text = ""
	if is_host:
		if not bool(state.get("can_start", false)):
			status_label.text = "Start erst möglich, wenn alle Plätze besetzt und alle Clients bereit sind."


func _fill_team(container: VBoxContainer, team: String, fmt: int, players: Array) -> void:
	for child in container.get_children():
		child.queue_free()
	for i in range(fmt):
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 8)
		container.add_child(row)
		var found: Dictionary = {}
		for p in players:
			if str(p.team) == team and int(p.slot) == (i if team == "blue" else fmt + i):
				found = p
				break
		var name_lbl := Label.new()
		name_lbl.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		if found.is_empty():
			name_lbl.text = "%d.  (frei)" % (i + 1)
			name_lbl.add_theme_color_override("font_color", Color(0.5, 0.56, 0.68))
			row.add_child(name_lbl)
		else:
			var tag := ""
			if bool(found.is_host):
				tag += "  [Host]"
			if bool(found.is_host) or bool(found.ready):
				tag += "  [bereit]"
			else:
				tag += "  [nicht bereit]"
			name_lbl.text = "%d.  %s%s" % [i + 1, str(found.name), tag]
			if bool(found.is_host) or bool(found.ready):
				name_lbl.add_theme_color_override("font_color", Color(0.92, 0.96, 1.0))
			else:
				name_lbl.add_theme_color_override("font_color", Color(1.0, 0.85, 0.6))
			row.add_child(name_lbl)
			if is_host and not bool(found.is_host):
				var kick_btn := Button.new()
				kick_btn.text = "Kick"
				kick_btn.custom_minimum_size = Vector2(70, 0)
				var pid := int(found.id)
				kick_btn.pressed.connect(func(): kick_requested.emit(pid))
				row.add_child(kick_btn)
