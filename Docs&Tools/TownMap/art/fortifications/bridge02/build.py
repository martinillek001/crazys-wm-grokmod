"""D4 crossing study. Run in Blender 4.5.17 with the neighbouring art archives."""

import bpy, json, random, math, sys, hashlib
from pathlib import Path
from mathutils import Vector

here = Path(__file__).resolve().parent
terrain = here.parents[1] / "terrain/production01/ground.blend"
module = here.parent / "v01/full/D4.blend"
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(terrain), load_ui=False, use_scripts=False)
s = bpy.context.scene
s.name = "D4 | East crossing"
removed = []
for ob in list(s.objects):
    if ob.name.split(".")[0] in ("Span", "Bridge deck"):
        removed.append(ob.name)
        bpy.data.objects.remove(ob, do_unlink=True)
assert "Span" in removed and len(removed) == 9 and s.objects.get("River")
with bpy.data.libraries.load(str(module), link=False) as (src, dst):
    dst.objects = [
        n for n in src.objects if n not in ["cam", "fill", "sun", "shadowcatcher"]
    ]


def collection(name):
    c = bpy.data.collections.new(name)
    s.collection.children.link(c)
    return c


span = collection("D4 | Nine arches")
for ob in dst.objects:
    for x in [113, 131, 149]:
        copy = ob.copy()
        copy.location += Vector((x, 27, -0.35))
        span.objects.link(copy)
stone = bpy.data.materials["Carrara"]
ash = [bpy.data.materials[f"Rose ashlar {i}"] for i in range(5)]
rng = random.Random(44)
# Piecewise linear deck elevations. Ease into the crown and into each road.
L = 26
H = 4.392 - 0.35


def curve(x):
    t = x / L
    return (
        t * t / 0.18
        if t < 0.1
        else (t - 0.05) / 0.9
        if t <= 0.9
        else 1 - (1 - t) ** 2 / 0.18
    )


def block(a, b, y, w, lo, hi, mat, name, bevel=0.014):
    verts = [
        (start + sign * i, 27 + sign * (y + j), z(i))
        for z in [lo, hi]
        for i, j in [(a, -w / 2), (b, -w / 2), (b, w / 2), (a, w / 2)]
    ]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(
        verts,
        [],
        [
            (3, 2, 1, 0),
            (4, 5, 6, 7),
            (0, 1, 5, 4),
            (1, 2, 6, 5),
            (2, 3, 7, 6),
            (3, 0, 4, 7),
        ],
    )
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    if bevel:
        mod = obj.modifiers.new("Dressed arris", "BEVEL")
        mod.width = bevel
        mod.segments = 1


def flat(k):
    return lambda x: k


for start, sign, road in [(78, 1, 0.047), (184, -1, 0.017)]:
    col = collection("West | Quay passage" if sign == 1 else "East | Country road")

    def z(i):
        return road + (H - road) * curve(i)

    for j in range(52):
        a = j * 0.5
        b = a + 0.5

        def lower(i):
            if sign == 1 and 19.5 <= a and b <= 23.5:
                return 1.94 + 0.87 * math.sqrt(max(0, 1 - ((i - 21.5) / 2) ** 2))
            return -0.37

        block(a, b, 0, 5.55, lower, lambda i: z(i) - 0.09, ash[2], "Core", 0)
        for side in (-1, 1):
            if sign == 1 and 19.5 <= a and b <= 23.5:
                block(
                    a,
                    b,
                    side * 2.78,
                    0.23,
                    lower,
                    lambda i: lower(i) + 0.29,
                    stone,
                    "Passage arch",
                )
            else:
                for n in range(8):
                    if z(a) - 0.17 < n * 0.5:
                        break
                    block(
                        a,
                        b,
                        side * 2.774,
                        0.075,
                        flat(n * 0.5 - 0.16),
                        lambda i: min(n * 0.5 + 0.34, z(i) - 0.155),
                        rng.choice(ash),
                        "Spandrel",
                    )
            block(
                a,
                b,
                side * 2.54,
                0.52,
                lambda i: z(i) - 0.16,
                lambda i: z(i) + 0.15,
                stone,
                "Curb",
            )
            block(
                a,
                b,
                side * 2.54,
                0.36,
                lambda i: z(i) + 0.15,
                lambda i: z(i) + 0.78,
                ash[1],
                "Parapet",
            )
            block(
                a,
                b,
                side * 2.54,
                0.49,
                lambda i: z(i) + 0.78,
                lambda i: z(i) + 0.90,
                stone,
                "Coping",
            )
        for k in range(6):
            block(
                a,
                b,
                (k - 2.5) * 0.76,
                0.76,
                lambda i: z(i) - 0.095,
                z,
                rng.choice(ash),
                "Paver",
                0.012,
            )
    for i in [0.38, 6.5, 13, 19, 24.9]:
        for side in [-1, 1]:
            for w, bot, top in [
                (0.69, -0.19, 0.18),
                (0.59, 0.18, 1.08),
                (0.73, 1.08, 1.24),
                (0.54, 1.24, 1.33),
            ]:
                block(
                    i - w / 2,
                    i + w / 2,
                    side * 2.54,
                    w,
                    flat(z(i) + bot),
                    flat(z(i) + top),
                    stone if w != 0.59 else ash[2],
                    "Pier",
                    0.03,
                )
assert abs(z(L) - H) < 1e-6
s.render.use_border = False
s.render.resolution_percentage = 100
s.render.image_settings.file_format = "PNG"
s.cycles.samples = 16
s.cycles.use_adaptive_sampling = False
s.cycles.max_bounces = 3
s["purpose"] = "DEC-D bridge approaches / pending review"


def view(name, target, scale, w, h, ang):
    cam = s.camera
    cam.rotation_euler = (math.radians(ang[0]), 0, math.radians(ang[1]))
    cam.location = Vector(target) + cam.rotation_euler.to_matrix() @ Vector((0, 0, 220))
    cam.data.ortho_scale = scale
    s.render.resolution_x = w
    s.render.resolution_y = h
    s.render.filepath = "//" + name + ".png"
    bpy.context.view_layer.update()


def render(name):
    s.render.filepath = str(here / (name + ".png"))
    bpy.ops.render.render(write_still=True)


view("Most", (131, 27, 1.7), 88, 1760, 1000, (60, 45))
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(here / "D4.blend"), compress=True)
(here / "layout.json").write_text(
    json.dumps(
        dict(
            terrain=sha(terrain),
            module=sha(module),
            removed=removed,
            river_z=-0.35,
            deck_z=H,
            ramp_length=L,
            west=[78, 104],
            east=[158, 184],
            quay_opening=[97.5, 101.5],
            axis_y=27,
        ),
        indent=2,
    )
    + "\n"
)
render("Most")
view("Nabrezi", (103, 27, 1.7), 36, 1080, 516, (73, 23))
render("Nabrezi")
view("Breh", (164, 27, 1.7), 46, 1150, 480, (70, 23))
render("Breh")
