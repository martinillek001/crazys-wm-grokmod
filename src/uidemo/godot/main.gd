extends Control
# The same two windows in Godot 4.8. The texts of the script are typed in here: the game's C++ and Lua are not connected.

const TEXT := Color("F2ECE4")
const MUTED := Color("B9AFC2")
const BRASS := Color("D9A441")
var regular: Font = load("res://fonts/Inter-Regular.ttf")
var semi: Font = load("res://fonts/Inter-SemiBold.ttf")
var cinzel: Font = load("res://fonts/Cinzel-Bold.ttf")
var answer := -1

func slice(file: String, l: int, t: int, r: int, b: int, pad := 0) -> StyleBoxTexture:
	var s := StyleBoxTexture.new()
	s.texture = load("res://kit/%s.png" % file)
	s.texture_margin_left = l; s.texture_margin_top = t; s.texture_margin_right = r; s.texture_margin_bottom = b
	s.set_content_margin_all(pad)
	return s

func label(text: String, font: Font, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l

func icon(name: String, color: Color, size := 20) -> TextureRect:
	var t := TextureRect.new()
	t.texture = load("res://icons/%s@2x.png" % name)
	t.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	t.custom_minimum_size = Vector2(size, size)
	t.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	t.modulate = color
	return t

func rich(text: String, size: int, color: Color) -> RichTextLabel:
	var r := RichTextLabel.new()
	r.bbcode_enabled = true
	r.fit_content = true
	r.add_theme_font_override("normal_font", regular)
	r.add_theme_font_override("bold_font", semi)
	r.add_theme_font_size_override("normal_font_size", size)
	r.add_theme_font_size_override("bold_font_size", size)
	r.add_theme_color_override("default_color", color)
	r.text = text
	return r

func button(text: String, look: String, index: int) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(120, 40)
	b.add_theme_font_override("font", semi)
	b.add_theme_font_size_override("font_size", 15)
	b.add_theme_color_override("font_color", TEXT)
	b.add_theme_stylebox_override("normal", slice("btn_%s_normal_m" % look, 8, 19, 8, 19))
	b.add_theme_stylebox_override("hover", slice("btn_%s_hover_m" % look, 8, 19, 8, 19))
	var ring := slice("focus_ring_r4", 10, 10, 10, 10)
	ring.set_expand_margin_all(4)
	b.add_theme_stylebox_override("focus", ring)
	b.pressed.connect(func(): answer = index)
	return b

func window(look: StyleBoxTexture) -> PanelContainer:
	var dim := ColorRect.new()
	dim.color = Color("14111A82")
	dim.set_anchors_preset(PRESET_FULL_RECT)
	add_child(dim)
	var box := PanelContainer.new()
	box.add_theme_stylebox_override("panel", look)
	add_child(box)
	var shadow := Panel.new()
	var s := slice("shadow_e3_r12", 120, 120, 120, 120)
	s.set_expand_margin_all(60)
	shadow.add_theme_stylebox_override("panel", s)
	shadow.show_behind_parent = true
	box.add_child(shadow)
	return box

func rise(box: Control) -> void:
	box.modulate.a = 0
	create_tween().tween_property(box, "modulate:a", 1.0, 0.18)

func clear() -> void:
	for c in get_children():
		if c.name != "Town": c.free()

func event() -> void:
	clear()
	var box := window(slice("card", 22, 22, 22, 22, 24))
	box.anchor_left = 0.5; box.anchor_right = 0.5; box.anchor_top = 1; box.anchor_bottom = 1
	var half: float = min(800, size.x * 0.47)
	box.offset_left = -half; box.offset_right = half; box.offset_bottom = -36; box.offset_top = -466
	box.grow_vertical = GROW_DIRECTION_BEGIN
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 24)
	box.add_child(row)
	var pic := TextureRect.new()
	pic.texture = load("res://Brothel0.jpg")
	pic.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	pic.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	pic.custom_minimum_size.x = 300
	row.add_child(pic)
	var names := VBoxContainer.new()
	names.set_anchors_preset(PRESET_BOTTOM_LEFT)
	names.offset_left = 14; names.offset_top = -58; names.offset_bottom = -10
	names.add_child(label("The Blue Fox", semi, 17, TEXT))
	names.add_child(label("a rival club", regular, 14, MUTED))
	pic.add_child(names)
	var talk := VBoxContainer.new()
	talk.size_flags_horizontal = SIZE_EXPAND_FILL
	talk.add_theme_constant_override("separation", 8)
	row.add_child(talk)
	talk.add_child(label("WALKING AROUND TOWN", semi, 13, BRASS))
	talk.add_child(rich("[b]Guard:[/b] \"Sir, please enjoy your drinks. You picked a really hot girl, and I know you want to touch things you are not allowed to.\"", 15, MUTED))
	talk.add_child(rich("The guard actually winks at you. \"But just between us gentlemen, for a sufficient tip, I won't be watching what you and the lady are doing.\"", 19, TEXT))
	talk.add_child(label("How do you respond?", semi, 16, TEXT))
	var first: Button = null
	var options := [["Pay the guard, and for the champagne and the girl's time.", "500 gold"],
		["Pay for the champagne and the girl's time, without tipping the guard.", "300 gold"],
		["Excuse yourself, go to the front door, and ask to see the manager.", ""]]
	for i in options.size():
		var b := Button.new()
		b.custom_minimum_size.y = 52
		var flat := StyleBoxFlat.new()
		flat.bg_color = Color("1E1925"); flat.border_color = Color("2E2736"); flat.set_border_width_all(1)
		var hover := flat.duplicate()
		hover.bg_color = Color("27212E")
		b.add_theme_stylebox_override("normal", flat)
		b.add_theme_stylebox_override("hover", hover)
		b.add_theme_stylebox_override("focus", slice("row_selected", 10, 6, 6, 6))
		b.pressed.connect(func(): answer = i)
		var line := HBoxContainer.new()
		line.set_anchors_preset(PRESET_FULL_RECT)
		line.offset_left = 14; line.offset_right = -14
		line.add_theme_constant_override("separation", 12)
		line.mouse_filter = MOUSE_FILTER_IGNORE
		var key := label(str(i + 1), semi, 11, MUTED)
		key.add_theme_stylebox_override("normal", slice("input_normal", 6, 6, 6, 6))
		key.custom_minimum_size = Vector2(20, 20)
		key.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		key.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		line.add_child(key)
		var words := label(options[i][0], regular, 16, TEXT)
		words.size_flags_horizontal = SIZE_EXPAND_FILL
		b.focus_entered.connect(func(): words.add_theme_font_override("font", semi))
		b.focus_exited.connect(func(): words.add_theme_font_override("font", regular))
		line.add_child(words)
		if options[i][1] != "":
			line.add_child(icon("gold", BRASS))
			line.add_child(label(options[i][1], semi, 15, BRASS))
		b.add_child(line)
		talk.add_child(b)
		if first == null: first = b
	first.grab_focus()
	rise(box)

func confirm() -> void:
	clear()
	var box := window(slice("panel_header", 16, 52, 16, 16))
	box.custom_minimum_size.x = 520
	box.anchor_left = 0.5; box.anchor_right = 0.5; box.anchor_top = 0.5; box.anchor_bottom = 0.5
	box.offset_left = 0; box.offset_right = 0; box.offset_top = 0; box.offset_bottom = 0
	box.grow_horizontal = GROW_DIRECTION_BOTH
	box.grow_vertical = GROW_DIRECTION_BOTH
	var margin := MarginContainer.new()
	for side in ["left", "right", "bottom"]: margin.add_theme_constant_override("margin_" + side, 24)
	box.add_child(margin)
	var all := VBoxContainer.new()
	all.add_theme_constant_override("separation", 10)
	margin.add_child(all)
	var head := HBoxContainer.new()
	head.custom_minimum_size.y = 58
	head.add_theme_constant_override("separation", 12)
	head.add_child(icon("sell", Color("EF6B6F")))
	head.add_child(label("Sell Mela Ross?", cinzel, 20, TEXT))
	all.add_child(head)
	var girl := HBoxContainer.new()
	girl.add_theme_constant_override("separation", 16)
	var round := label("MR", semi, 16, TEXT)
	var disc := StyleBoxFlat.new()
	disc.bg_color = Color("7A2E4D"); disc.set_corner_radius_all(24)
	round.add_theme_stylebox_override("normal", disc)
	round.custom_minimum_size = Vector2(48, 48)
	round.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	round.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	girl.add_child(round)
	var who := VBoxContainer.new()
	who.add_child(label("Mela Ross", semi, 18, TEXT))
	who.add_child(label("Slave · Level 4 · Masseuse (A)", regular, 14, MUTED))
	girl.add_child(who)
	all.add_child(girl)
	for l in [["gold", "You get 1 450 gold", "4CBF82"], ["exit", "She leaves for good with her items", "EF6B6F"], ["warning", "This can't be undone", "EE8A3C"]]:
		var line := HBoxContainer.new()
		line.add_theme_constant_override("separation", 12)
		line.add_child(icon(l[0], Color(l[2])))
		line.add_child(label(l[1], regular, 16, TEXT))
		all.add_child(line)
	var gap := Control.new()
	gap.custom_minimum_size.y = 12
	all.add_child(gap)
	var answers := HBoxContainer.new()
	var safe := button("Keep her", "secondary", 0)
	safe.shortcut = Shortcut.new()
	var esc := InputEventKey.new()
	esc.keycode = KEY_ESCAPE
	safe.shortcut.events = [esc]
	answers.add_child(safe)
	var space := Control.new()
	space.size_flags_horizontal = SIZE_EXPAND_FILL
	answers.add_child(space)
	var danger := button("Sell for 1 450", "danger", 1)
	danger.icon = load("res://icons/sell@2x.png")
	danger.add_theme_constant_override("icon_max_width", 20)
	danger.custom_minimum_size.x = 170
	answers.add_child(danger)
	all.add_child(answers)
	safe.grab_focus()
	rise(box)

func key(code: Key) -> void:
	for down in [true, false]:
		var e := InputEventKey.new()
		e.keycode = code; e.physical_keycode = code; e.pressed = down
		Input.parse_input_event(e)
	for i in 3: await get_tree().process_frame

func shot(name: String) -> void:
	await get_tree().create_timer(0.3).timeout
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png("%s/godot_%s_%d.png" % [OS.get_cmdline_user_args()[0], name, get_window().size.x])

func _ready() -> void:
	var w := get_window().size.x
	# the same smallest scale as the game
	get_window().content_scale_mode = Window.CONTENT_SCALE_MODE_DISABLED
	get_window().content_scale_factor = max(0.875, get_window().size.y / 1080.0)
	var town := TextureRect.new()
	town.name = "Town"
	town.texture = load("res://town_%d.png" % w)
	town.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	town.set_anchors_preset(PRESET_FULL_RECT)
	add_child(town)
	await get_tree().process_frame
	event()
	await get_tree().process_frame
	await key(KEY_DOWN)
	await shot("event")
	await key(KEY_ENTER)
	print("event answered with ", answer, " (expected 1)")
	confirm()
	await shot("confirm")
	var at := Vector2.ZERO
	for b in find_children("*", "Button", true, false): if b.text.begins_with("Sell"): at = b.get_global_rect().get_center()
	for down in [true, false]:
		var e := InputEventMouseButton.new()
		e.button_index = MOUSE_BUTTON_LEFT; e.pressed = down
		e.position = at * get_window().content_scale_factor; e.global_position = e.position
		Input.parse_input_event(e)
		await get_tree().process_frame
	await get_tree().process_frame
	print("confirm answered with ", answer, " (1 = sell, by mouse)")
	get_tree().quit()
