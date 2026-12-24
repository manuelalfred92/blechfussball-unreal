extends RefCounted
## Gemeinsames UI-Design im Stil einer modernen Sport-Arena:
## dunkles Blau, Orange/Blau-Akzente, kräftige weiße Schrift, abgerundete Panels.

const BLUE := Color(0.16, 0.47, 1.0)
const ORANGE := Color(1.0, 0.47, 0.12)
const TEXT := Color(0.94, 0.97, 1.0)
const MUTED := Color(0.66, 0.74, 0.88)
const PANEL_BG := Color(0.05, 0.09, 0.19, 0.94)


static func stylebox(bg: Color, border: Color, border_w: int = 2, radius: int = 8, pad: int = 12) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.border_width_left = border_w
	sb.border_width_right = border_w
	sb.border_width_top = border_w
	sb.border_width_bottom = border_w
	sb.corner_radius_top_left = radius
	sb.corner_radius_top_right = radius
	sb.corner_radius_bottom_left = radius
	sb.corner_radius_bottom_right = radius
	sb.content_margin_left = pad
	sb.content_margin_right = pad
	sb.content_margin_top = int(pad * 0.6)
	sb.content_margin_bottom = int(pad * 0.6)
	return sb


static func build_theme() -> Theme:
	var t := Theme.new()
	t.default_font_size = 18

	# Buttons
	t.set_stylebox("normal", "Button", stylebox(Color(0.08, 0.17, 0.36), Color(0.28, 0.52, 0.95), 2, 6, 14))
	t.set_stylebox("hover", "Button", stylebox(Color(0.12, 0.26, 0.52), Color(0.45, 0.7, 1.0), 2, 6, 14))
	t.set_stylebox("pressed", "Button", stylebox(Color(0.06, 0.12, 0.26), Color(1.0, 0.55, 0.2), 2, 6, 14))
	t.set_stylebox("focus", "Button", stylebox(Color(0.0, 0.0, 0.0, 0.0), Color(1.0, 0.62, 0.25), 3, 6, 14))
	t.set_stylebox("disabled", "Button", stylebox(Color(0.08, 0.10, 0.15), Color(0.25, 0.3, 0.4), 1, 6, 14))
	t.set_color("font_color", "Button", TEXT)
	t.set_color("font_hover_color", "Button", Color(1, 1, 1))
	t.set_color("font_pressed_color", "Button", Color(1.0, 0.85, 0.6))
	t.set_color("font_focus_color", "Button", Color(1, 1, 1))
	t.set_color("font_disabled_color", "Button", Color(0.45, 0.5, 0.6))
	t.set_font_size("font_size", "Button", 18)

	# Panels
	t.set_stylebox("panel", "PanelContainer", stylebox(PANEL_BG, Color(0.22, 0.36, 0.62, 0.9), 1, 12, 18))

	# Eingabefelder
	t.set_stylebox("normal", "LineEdit", stylebox(Color(0.03, 0.06, 0.13), Color(0.2, 0.32, 0.55), 1, 5, 10))
	t.set_stylebox("focus", "LineEdit", stylebox(Color(0.03, 0.06, 0.13), Color(0.4, 0.65, 1.0), 2, 5, 10))
	t.set_color("font_color", "LineEdit", TEXT)
	t.set_color("font_placeholder_color", "LineEdit", Color(0.5, 0.58, 0.72))

	# Popup-Menüs (OptionButton)
	t.set_stylebox("panel", "PopupMenu", stylebox(Color(0.05, 0.09, 0.19), Color(0.3, 0.45, 0.7), 1, 6, 8))
	t.set_color("font_color", "PopupMenu", TEXT)
	t.set_color("font_hover_color", "PopupMenu", Color(1, 1, 1))

	# Slider
	t.set_stylebox("slider", "HSlider", stylebox(Color(0.1, 0.15, 0.26), Color(0.2, 0.3, 0.5), 1, 4, 4))
	t.set_stylebox("grabber_area", "HSlider", stylebox(Color(0.2, 0.45, 0.9), Color(0.4, 0.65, 1.0), 0, 4, 4))
	t.set_stylebox("grabber_area_highlight", "HSlider", stylebox(Color(0.3, 0.55, 1.0), Color(0.55, 0.75, 1.0), 0, 4, 4))

	# Fortschrittsbalken
	t.set_stylebox("background", "ProgressBar", stylebox(Color(0.06, 0.09, 0.16), Color(0.25, 0.35, 0.55), 1, 6, 4))
	t.set_stylebox("fill", "ProgressBar", stylebox(Color(1.0, 0.62, 0.15), Color(1.0, 0.75, 0.35), 1, 6, 4))

	# Labels
	t.set_color("font_color", "Label", TEXT)

	return t


static func make_background() -> Control:
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE

	var grad := Gradient.new()
	grad.colors = PackedColorArray([Color(0.03, 0.06, 0.14), Color(0.05, 0.10, 0.24), Color(0.02, 0.04, 0.09)])
	grad.offsets = PackedFloat32Array([0.0, 0.5, 1.0])
	var tex := GradientTexture2D.new()
	tex.gradient = grad
	tex.width = 256
	tex.height = 256
	tex.fill_from = Vector2(0.0, 0.0)
	tex.fill_to = Vector2(1.0, 1.0)
	var bg := TextureRect.new()
	bg.texture = tex
	bg.stretch_mode = TextureRect.STRETCH_SCALE
	bg.set_anchors_preset(Control.PRESET_FULL_RECT)
	bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(bg)

	# Akzentleisten oben (Orange) und unten (Blau)
	var top := ColorRect.new()
	top.color = Color(1.0, 0.47, 0.12, 0.9)
	top.set_anchors_preset(Control.PRESET_TOP_WIDE)
	top.offset_bottom = 5
	top.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(top)
	var bottom := ColorRect.new()
	bottom.color = Color(0.16, 0.47, 1.0, 0.9)
	bottom.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	bottom.offset_top = -5
	bottom.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(bottom)
	return root


static func card_style(accent: Color) -> StyleBoxFlat:
	return stylebox(Color(0.06, 0.10, 0.21, 0.94), Color(accent.r, accent.g, accent.b, 0.75), 2, 10, 14)


static func header_label(text: String, accent: Color, size: int = 20) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", accent)
	return l
