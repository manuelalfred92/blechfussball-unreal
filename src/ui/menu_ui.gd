extends Control
## Hauptmenü: Spielername, Hosten (Format/Port/Passwort), Beitreten (IP/Port/Passwort),
## Offline: Match gegen Bots und Training, Steuerung, Einstellungen, Beenden.

signal host_requested(player_name: String, fmt: int, port: int, password: String)
signal join_requested(player_name: String, address: String, port: int, password: String)
signal bots_requested(fmt: int, difficulty: int)
signal training_requested(mode: String)
signal settings_changed(settings: Dictionary)
signal quit_requested

const Cfg = preload("res://src/config.gd")
const UiTheme = preload("res://src/ui/ui_theme.gd")

var settings := {
	"cam_dist": 2.9, "cam_height": 1.15, "cam_fov": 82.0,
	"sfx_volume": 0.8, "master_volume": 0.9,
}

var name_edit: LineEdit
var format_opt: OptionButton
var host_port_edit: LineEdit
var host_pwd_edit: LineEdit
var ip_edit: LineEdit
var join_port_edit: LineEdit
var join_pwd_edit: LineEdit
var bots_fmt_opt: OptionButton
var bots_diff_opt: OptionButton
var training_mode_opt: OptionButton
var status_label: Label
var controller_label: Label
var host_btn: Button
var join_btn: Button
var bots_btn: Button
var training_btn: Button
var controls_overlay: Control
var settings_overlay: Control
var controls_close_btn: Button
var settings_close_btn: Button


func _ready() -> void:
	set_anchors_preset(Control.PRESET_FULL_RECT)
	theme = UiTheme.build_theme()
	add_child(UiTheme.make_background())

	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(center)

	var panel := PanelContainer.new()
	panel.custom_minimum_size = Vector2(1080, 0)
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

	# --- Kopf ---
	var title := Label.new()
	title.text = "BLECHFUSSBALL"
	title.add_theme_font_size_override("font_size", 52)
	title.add_theme_color_override("font_color", Color(1, 1, 1))
	title.add_theme_color_override("font_outline_color", Color(0.16, 0.47, 1.0, 0.85))
	title.add_theme_constant_override("outline_size", 10)
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	vbox.add_child(title)

	var sub := Label.new()
	sub.text = "KLASSISCHER BLECHFUSSBALL  ·  1v1  ·  2v2  ·  3v3  ·  4v4"
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	sub.add_theme_font_size_override("font_size", 16)
	sub.add_theme_color_override("font_color", Color(1.0, 0.62, 0.25))
	vbox.add_child(sub)

	var name_row := HBoxContainer.new()
	name_row.add_theme_constant_override("separation", 10)
	vbox.add_child(name_row)
	var name_lbl := Label.new()
	name_lbl.text = "Spielername"
	name_row.add_child(name_lbl)
	name_edit = LineEdit.new()
	name_edit.placeholder_text = "z. B. Manu"
	name_edit.max_length = 20
	name_edit.text = "Spieler"
	name_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	name_row.add_child(name_edit)

	# --- Zwei Spalten: Online links, Offline rechts ---
	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", 16)
	cols.size_flags_vertical = Control.SIZE_EXPAND_FILL
	vbox.add_child(cols)

	# Linke Spalte
	var left_col := VBoxContainer.new()
	left_col.add_theme_constant_override("separation", 12)
	left_col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	cols.add_child(left_col)

	# Hosten
	var host_card := PanelContainer.new()
	host_card.add_theme_stylebox_override("panel", UiTheme.card_style(UiTheme.ORANGE))
	left_col.add_child(host_card)
	var host_box := VBoxContainer.new()
	host_box.add_theme_constant_override("separation", 6)
	host_card.add_child(host_box)
	host_box.add_child(UiTheme.header_label("SPIEL HOSTEN", UiTheme.ORANGE))
	var fmt_row := HBoxContainer.new()
	fmt_row.add_theme_constant_override("separation", 8)
	host_box.add_child(fmt_row)
	var fmt_lbl := Label.new()
	fmt_lbl.text = "Format"
	fmt_row.add_child(fmt_lbl)
	format_opt = OptionButton.new()
	format_opt.add_item("1v1 (2 Spieler)", 1)
	format_opt.add_item("2v2 (4 Spieler)", 2)
	format_opt.add_item("3v3 (6 Spieler)", 3)
	format_opt.add_item("4v4 (8 Spieler)", 4)
	format_opt.select(1)
	fmt_row.add_child(format_opt)
	var port_row := HBoxContainer.new()
	port_row.add_theme_constant_override("separation", 8)
	host_box.add_child(port_row)
	var port_lbl := Label.new()
	port_lbl.text = "UDP-Port"
	port_row.add_child(port_lbl)
	host_port_edit = LineEdit.new()
	host_port_edit.text = str(Cfg.DEFAULT_PORT)
	host_port_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	port_row.add_child(host_port_edit)
	var hpwd_row := HBoxContainer.new()
	hpwd_row.add_theme_constant_override("separation", 8)
	host_box.add_child(hpwd_row)
	var hpwd_lbl := Label.new()
	hpwd_lbl.text = "Passwort (optional)"
	hpwd_row.add_child(hpwd_lbl)
	host_pwd_edit = LineEdit.new()
	host_pwd_edit.secret = true
	host_pwd_edit.max_length = 32
	host_pwd_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hpwd_row.add_child(host_pwd_edit)
	host_btn = Button.new()
	host_btn.text = "Spiel hosten"
	host_btn.pressed.connect(_on_host_pressed)
	host_box.add_child(host_btn)

	# Beitreten
	var join_card := PanelContainer.new()
	join_card.add_theme_stylebox_override("panel", UiTheme.card_style(UiTheme.BLUE))
	left_col.add_child(join_card)
	var join_box := VBoxContainer.new()
	join_box.add_theme_constant_override("separation", 6)
	join_card.add_child(join_box)
	join_box.add_child(UiTheme.header_label("SPIEL BEITRETEN", Color(0.45, 0.68, 1.0)))
	var ip_row := HBoxContainer.new()
	ip_row.add_theme_constant_override("separation", 8)
	join_box.add_child(ip_row)
	var ip_lbl := Label.new()
	ip_lbl.text = "IP / Hostname"
	ip_row.add_child(ip_lbl)
	ip_edit = LineEdit.new()
	ip_edit.text = "127.0.0.1"
	ip_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	ip_row.add_child(ip_edit)
	var jport_row := HBoxContainer.new()
	jport_row.add_theme_constant_override("separation", 8)
	join_box.add_child(jport_row)
	var jport_lbl := Label.new()
	jport_lbl.text = "UDP-Port"
	jport_row.add_child(jport_lbl)
	join_port_edit = LineEdit.new()
	join_port_edit.text = str(Cfg.DEFAULT_PORT)
	join_port_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	jport_row.add_child(join_port_edit)
	var jpwd_row := HBoxContainer.new()
	jpwd_row.add_theme_constant_override("separation", 8)
	join_box.add_child(jpwd_row)
	var jpwd_lbl := Label.new()
	jpwd_lbl.text = "Passwort (optional)"
	jpwd_row.add_child(jpwd_lbl)
	join_pwd_edit = LineEdit.new()
	join_pwd_edit.secret = true
	join_pwd_edit.max_length = 32
	join_pwd_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	jpwd_row.add_child(join_pwd_edit)
	join_btn = Button.new()
	join_btn.text = "Beitreten"
	join_btn.pressed.connect(_on_join_pressed)
	join_box.add_child(join_btn)

	# Rechte Spalte
	var right_col := VBoxContainer.new()
	right_col.add_theme_constant_override("separation", 12)
	right_col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	cols.add_child(right_col)

	# Gegen Bots
	var bots_card := PanelContainer.new()
	bots_card.add_theme_stylebox_override("panel", UiTheme.card_style(Color(0.55, 0.75, 1.0)))
	right_col.add_child(bots_card)
	var bots_box := VBoxContainer.new()
	bots_box.add_theme_constant_override("separation", 6)
	bots_card.add_child(bots_box)
	bots_box.add_child(UiTheme.header_label("GEGEN BOTS  ·  OFFLINE", Color(0.65, 0.82, 1.0)))
	var bfmt_row := HBoxContainer.new()
	bfmt_row.add_theme_constant_override("separation", 8)
	bots_box.add_child(bfmt_row)
	var bfmt_lbl := Label.new()
	bfmt_lbl.text = "Format"
	bfmt_row.add_child(bfmt_lbl)
	bots_fmt_opt = OptionButton.new()
	bots_fmt_opt.add_item("1v1 (du gegen 1 Bot)", 1)
	bots_fmt_opt.add_item("2v2 (du + 1 Bot gegen 2 Bots)", 2)
	bots_fmt_opt.add_item("3v3 (du + 2 Bots gegen 3 Bots)", 3)
	bots_fmt_opt.add_item("4v4 (du + 3 Bots gegen 4 Bots)", 4)
	bots_fmt_opt.select(1)
	bfmt_row.add_child(bots_fmt_opt)
	var bdiff_row := HBoxContainer.new()
	bdiff_row.add_theme_constant_override("separation", 8)
	bots_box.add_child(bdiff_row)
	var bdiff_lbl := Label.new()
	bdiff_lbl.text = "Schwierigkeit"
	bdiff_row.add_child(bdiff_lbl)
	bots_diff_opt = OptionButton.new()
	bots_diff_opt.add_item("Leicht", 0)
	bots_diff_opt.add_item("Normal", 1)
	bots_diff_opt.add_item("Schwer", 2)
	bots_diff_opt.select(1)
	bdiff_row.add_child(bots_diff_opt)
	bots_btn = Button.new()
	bots_btn.text = "Match gegen Bots starten"
	bots_btn.pressed.connect(_on_bots_pressed)
	bots_box.add_child(bots_btn)

	# Training
	var training_card := PanelContainer.new()
	training_card.add_theme_stylebox_override("panel", UiTheme.card_style(Color(1.0, 0.75, 0.35)))
	right_col.add_child(training_card)
	var train_box := VBoxContainer.new()
	train_box.add_theme_constant_override("separation", 6)
	training_card.add_child(train_box)
	train_box.add_child(UiTheme.header_label("TRAINING  ·  OFFLINE", Color(1.0, 0.78, 0.4)))
	var tmode_row := HBoxContainer.new()
	tmode_row.add_theme_constant_override("separation", 8)
	train_box.add_child(tmode_row)
	var tmode_lbl := Label.new()
	tmode_lbl.text = "Übung"
	tmode_row.add_child(tmode_lbl)
	training_mode_opt = OptionButton.new()
	training_mode_opt.add_item("Freies Training", 0)
	training_mode_opt.add_item("Schusstraining", 1)
	training_mode_opt.add_item("Flankentraining (hohe Bälle)", 2)
	training_mode_opt.select(0)
	tmode_row.add_child(training_mode_opt)
	training_btn = Button.new()
	training_btn.text = "Training starten"
	training_btn.pressed.connect(_on_training_pressed)
	train_box.add_child(training_btn)

	# --- Fußzeile ---
	var btn_row := HBoxContainer.new()
	btn_row.add_theme_constant_override("separation", 10)
	btn_row.alignment = BoxContainer.ALIGNMENT_CENTER
	vbox.add_child(btn_row)
	var controls_btn := Button.new()
	controls_btn.text = "Steuerung"
	controls_btn.pressed.connect(func(): _open_overlay(controls_overlay, controls_close_btn))
	btn_row.add_child(controls_btn)
	var settings_btn := Button.new()
	settings_btn.text = "Einstellungen"
	settings_btn.pressed.connect(func(): _open_overlay(settings_overlay, settings_close_btn))
	btn_row.add_child(settings_btn)
	var quit_btn := Button.new()
	quit_btn.text = "Beenden"
	quit_btn.pressed.connect(func(): quit_requested.emit())
	btn_row.add_child(quit_btn)

	controller_label = Label.new()
	controller_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	controller_label.add_theme_font_size_override("font_size", 14)
	controller_label.add_theme_color_override("font_color", UiTheme.MUTED)
	vbox.add_child(controller_label)

	status_label = Label.new()
	status_label.text = ""
	status_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	status_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	status_label.add_theme_color_override("font_color", Color(1.0, 0.75, 0.55))
	vbox.add_child(status_label)

	# --- Overlay: Steuerung ---
	controls_overlay = _make_overlay_base()
	add_child(controls_overlay)
	var cpanel := PanelContainer.new()
	cpanel.custom_minimum_size = Vector2(780, 0)
	controls_overlay.get_node("Center").add_child(cpanel)
	var cmargin := MarginContainer.new()
	cmargin.add_theme_constant_override("margin_left", 24)
	cmargin.add_theme_constant_override("margin_right", 24)
	cmargin.add_theme_constant_override("margin_top", 18)
	cmargin.add_theme_constant_override("margin_bottom", 18)
	cpanel.add_child(cmargin)
	var cv := VBoxContainer.new()
	cv.add_theme_constant_override("separation", 10)
	cmargin.add_child(cv)
	cv.add_child(UiTheme.header_label("STEUERUNG", UiTheme.ORANGE, 26))
	var ctext := Label.new()
	ctext.text = "TASTATUR\nW/S – Gas, Bremse, Rückwärts (in der Luft: Pitch)\nA/D – Lenken am Boden, Luftsteuerung\nLeertaste – Sprung, Doppelsprung, mit W/A/S/D gerichteter Flip\nShift – Boost\nStrg – Powerslide\nQ/E – Air Roll\nC – Ballkamera\nTab – Spielerliste / Statistiken\nEsc – Spielmenü\n\nTRAINING\nR – Ball zurücksetzen (Übung: neuer Ball)\nT – Fahrzeug zurücksetzen\n\nGAMEPAD (Xbox-kompatibel)\nLinker Stick – Lenken\nRT / LT – Gas / Bremse\nA – Sprung / Doppelsprung / Flip\nB – Boost\nX – Powerslide\nY – Ballkamera\nLB / RB – Air Roll\nBack – Statistiken\nStart – Spielmenü\n\nMenüs: D-Pad/Stick navigieren, A bestätigen, B zurück"
	ctext.add_theme_font_size_override("font_size", 15)
	cv.add_child(ctext)
	controls_close_btn = Button.new()
	controls_close_btn.text = "Schließen"
	controls_close_btn.pressed.connect(func(): _close_overlays())
	cv.add_child(controls_close_btn)

	# --- Overlay: Einstellungen ---
	settings_overlay = _make_overlay_base()
	add_child(settings_overlay)
	var spanel := PanelContainer.new()
	spanel.custom_minimum_size = Vector2(620, 0)
	settings_overlay.get_node("Center").add_child(spanel)
	var smargin := MarginContainer.new()
	smargin.add_theme_constant_override("margin_left", 24)
	smargin.add_theme_constant_override("margin_right", 24)
	smargin.add_theme_constant_override("margin_top", 18)
	smargin.add_theme_constant_override("margin_bottom", 18)
	spanel.add_child(smargin)
	var sv := VBoxContainer.new()
	sv.add_theme_constant_override("separation", 8)
	smargin.add_child(sv)
	sv.add_child(UiTheme.header_label("EINSTELLUNGEN", UiTheme.ORANGE, 26))
	_add_slider(sv, "Gesamtlautstärke", "master_volume", 0.0, 1.0, 0.05)
	_add_slider(sv, "Effektlautstärke", "sfx_volume", 0.0, 1.0, 0.05)
	_add_slider(sv, "Kamera-Distanz", "cam_dist", 2.0, 10.0, 0.2)
	_add_slider(sv, "Kamera-Höhe", "cam_height", 0.6, 5.0, 0.1)
	_add_slider(sv, "Kamera-Blickwinkel (FOV)", "cam_fov", 60.0, 115.0, 1.0)
	settings_close_btn = Button.new()
	settings_close_btn.text = "Schließen"
	settings_close_btn.pressed.connect(func(): _close_overlays())
	sv.add_child(settings_close_btn)

	_refresh_controller()
	Input.joy_connection_changed.connect(func(_device: int, _connected: bool): _refresh_controller())
	call_deferred("grab_default_focus")


func _make_overlay_base() -> Control:
	var base := Control.new()
	base.set_anchors_preset(Control.PRESET_FULL_RECT)
	base.visible = false
	var dim := ColorRect.new()
	dim.color = Color(0.0, 0.0, 0.0, 0.62)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	base.add_child(dim)
	var center := CenterContainer.new()
	center.name = "Center"
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	base.add_child(center)
	return base


func _open_overlay(overlay: Control, focus_btn: Button) -> void:
	controls_overlay.visible = false
	settings_overlay.visible = false
	overlay.visible = true
	if focus_btn != null:
		focus_btn.grab_focus()


func _close_overlays() -> void:
	controls_overlay.visible = false
	settings_overlay.visible = false
	grab_default_focus()


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_cancel") and (controls_overlay.visible or settings_overlay.visible):
		_close_overlays()
		accept_event()


func grab_default_focus() -> void:
	if not is_inside_tree() or not visible:
		return
	if controls_overlay.visible:
		controls_close_btn.grab_focus()
	elif settings_overlay.visible:
		settings_close_btn.grab_focus()
	else:
		host_btn.grab_focus()


func _refresh_controller() -> void:
	if controller_label == null:
		return
	var ids := Input.get_connected_joypads()
	if ids.is_empty():
		controller_label.text = "Controller: keiner erkannt – Gamepad anschließen (wird automatisch erkannt)"
		return
	var names: Array = []
	for id in ids:
		var nm := Input.get_joy_name(id)
		if nm == "":
			nm = "Gamepad %d" % id
		names.append(nm)
	controller_label.text = "Controller: " + ", ".join(names)


func _add_slider(parent: Node, title: String, key: String, min_v: float, max_v: float, step: float) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	parent.add_child(row)
	var lbl := Label.new()
	lbl.text = title
	lbl.custom_minimum_size = Vector2(280, 0)
	row.add_child(lbl)
	var slider := HSlider.new()
	slider.min_value = min_v
	slider.max_value = max_v
	slider.step = step
	slider.value = float(settings.get(key, min_v))
	slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(slider)
	var val_lbl := Label.new()
	val_lbl.text = "%.2f" % slider.value
	val_lbl.custom_minimum_size = Vector2(60, 0)
	row.add_child(val_lbl)
	slider.value_changed.connect(func(v: float):
		settings[key] = v
		val_lbl.text = "%.2f" % v
		settings_changed.emit(settings)
	)


func set_status(text: String) -> void:
	status_label.text = text


func set_player_name(pname: String) -> void:
	if name_edit.text.strip_edges() == "":
		name_edit.text = pname


func get_player_name() -> String:
	var n := name_edit.text.strip_edges()
	return n if n != "" else "Spieler"


func _on_host_pressed() -> void:
	var pname := get_player_name()
	var port := int(host_port_edit.text.strip_edges())
	if port < 1024 or port > 65535:
		set_status("Ungültiger Port. Bitte 1024–65535 verwenden.")
		return
	set_status("")
	host_requested.emit(pname, format_opt.get_selected_id(), port, host_pwd_edit.text)


func _on_join_pressed() -> void:
	var pname := get_player_name()
	var address := ip_edit.text.strip_edges()
	if address == "":
		set_status("Bitte IP-Adresse oder Hostnamen angeben.")
		return
	var port := int(join_port_edit.text.strip_edges())
	if port < 1 or port > 65535:
		set_status("Ungültiger Port. Bitte 1–65535 verwenden.")
		return
	set_status("")
	join_requested.emit(pname, address, port, join_pwd_edit.text)


func _on_bots_pressed() -> void:
	set_status("")
	bots_requested.emit(bots_fmt_opt.get_selected_id(), bots_diff_opt.get_selected_id())


func _on_training_pressed() -> void:
	set_status("")
	var modes := ["free", "shots", "aerial"]
	var idx := training_mode_opt.get_selected_id()
	training_requested.emit(modes[clampi(idx, 0, 2)])
