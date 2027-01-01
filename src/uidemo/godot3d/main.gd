extends Node3D
# The same models as on the map, as a real 3D town: free camera, moving sun, real shadows and lights.
var cam := Camera3D.new()
var sun := DirectionalLight3D.new()
var env := Environment.new()
var t := 0.0
var mid := Vector3(262, 0, 5)
var lamps: Array[OmniLight3D] = []
var glass: Array[StandardMaterial3D] = []

func mat(c: Color, rough := .9) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = rough
	return m

func plane(size: Vector2, at: Vector3, m: Material, yaw := 0.0) -> void:
	var p := MeshInstance3D.new()
	var q := PlaneMesh.new()
	q.size = size
	p.mesh = q
	p.position = at
	p.rotation_degrees.y = yaw
	p.material_override = m
	add_child(p)

func _ready() -> void:
	var noise := FastNoiseLite.new()
	noise.frequency = .02
	var tex := NoiseTexture2D.new()
	tex.noise = noise
	tex.seamless = true
	var ramp := Gradient.new()
	ramp.colors = PackedColorArray([Color(.16, .27, .07), Color(.33, .43, .14)])
	tex.color_ramp = ramp
	var grass := mat(Color.WHITE)
	grass.albedo_texture = tex
	grass.uv1_scale = Vector3(30, 30, 1)
	plane(Vector2(1400, 1400), mid, grass)
	plane(Vector2(225, 235), mid + Vector3(8, .05, 5), mat(Color(.36, .30, .29)))
	var ripple := NoiseTexture2D.new()
	ripple.noise = noise
	ripple.seamless = true
	ripple.as_normal_map = true
	ripple.bump_strength = 6
	var water := mat(Color(.05, .22, .36), .12)
	water.normal_enabled = true
	water.normal_texture = ripple
	water.uv1_scale = Vector3(8, 60, 1)
	water.metallic = .3
	plane(Vector2(54, 1400), mid + Vector3(150, .1, 0), water)
	var layout: Array = JSON.parse_string(FileAccess.get_file_as_string("res://layout.json"))
	var scenes := {}
	var n := 0
	for e in layout:
		if not scenes.has(e[0]): scenes[e[0]] = load("res://%s.glb" % e[0])
		var s: Node3D = scenes[e[0]].instantiate()
		s.position = Vector3(e[1], 0.1, -e[2])
		add_child(s)
		for m in s.find_children("*", "MeshInstance3D", true, false):
			for i in m.mesh.get_surface_count():
				var mm = m.mesh.surface_get_material(i)
				if mm is StandardMaterial3D and mm.emission_enabled and not glass.has(mm): glass.append(mm)
		n += 1
		if n % 5 == 0 and not e[0].begins_with("tree"):
			var l := OmniLight3D.new()
			l.position = s.position + Vector3(3, 3.5, 5)
			l.omni_range = 16
			l.light_color = Color(1, .6, .28)
			l.light_energy = 0
			add_child(l)
			lamps.append(l)
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 420
	add_child(sun)
	var sky := ProceduralSkyMaterial.new()
	env.sky = Sky.new()
	env.sky.sky_material = sky
	env.background_mode = Environment.BG_SKY
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.fog_enabled = true
	env.fog_sky_affect = 0.0
	env.fog_density = .00025
	env.glow_enabled = true
	env.glow_intensity = .8
	var w := WorldEnvironment.new()
	w.environment = env
	add_child(w)
	cam.fov = 42
	cam.far = 1500
	add_child(cam)
	set_time(0)

func set_time(now: float) -> void:
	var k := smoothstep(0.0, 1.0, now / 14.0)
	var a := lerpf(-.9, 1.1, k)
	var high := lerpf(150, 34, smoothstep(0., .6, k))
	var far := lerpf(230, 62, smoothstep(0., .6, k))
	var look := mid.lerp(Vector3(275, 2, 10), k)
	cam.position = look + Vector3(sin(a) * far, high, cos(a) * far)
	cam.look_at(look)
	var night := smoothstep(6.5, 10.5, now)
	sun.rotation_degrees = Vector3(lerpf(-52, -8, smoothstep(0., 8., now)), -40 + now * 6, 0)
	if night > .5: sun.rotation_degrees = Vector3(-40, 30, 0)
	sun.light_color = Color(1, .93, .82).lerp(Color(1, .5, .25), smoothstep(3., 7., now)).lerp(Color(.45, .55, 1), smoothstep(8., 9., now))
	sun.light_energy = lerpf(1.5, .0, smoothstep(6.5, 8.4, now)) + .22 * smoothstep(8.6, 10.5, now)
	env.ambient_light_color = Color(.62, .70, .9).lerp(Color(.16, .20, .42), night)
	env.ambient_light_energy = lerpf(.75, .5, night)
	var sky: ProceduralSkyMaterial = env.sky.sky_material
	sky.sky_top_color = Color(.25, .45, .8).lerp(Color(.02, .03, .1), night)
	sky.sky_horizon_color = Color(.75, .78, .85).lerp(Color(.95, .5, .3), smoothstep(3., 7., now)).lerp(Color(.06, .07, .18), night)
	sky.ground_horizon_color = sky.sky_horizon_color
	env.fog_light_color = sky.sky_horizon_color
	for l in lamps: l.light_energy = 2.6 * night
	for g in glass: g.emission_energy_multiplier = lerpf(.5, 2.6, night)

func _process(_d: float) -> void:
	pass

func _enter_tree() -> void:
	_shots.call_deferred()

func _shots() -> void:
	for s in [["day", 3.0, 0], ["dusk", 6.3, 0], ["night", 11.0, 0], ["street", 11.0, 1]]:
		set_time(s[1])
		if s[2] == 1:
			cam.position = Vector3(262, 4, 42)
			cam.look_at(Vector3(282, 7, -10))
			cam.fov = 62
		for i in 3: await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("/tmp/town/g3_%s.png" % s[0])
	get_tree().quit()
