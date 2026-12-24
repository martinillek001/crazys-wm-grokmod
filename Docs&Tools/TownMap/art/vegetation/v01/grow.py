"""DEC-E1. Run with bpy 4.5.17 and a panel ID, E1 through E5."""

from pathlib import Path
import bpy, sys, math, random, json
from math import sin, cos, pi, tau
from mathutils import Vector as V

base = Path(__file__).resolve().parent
sys.path.insert(
    0, str(base if (base / "lib.py").exists() else base.parents[2] / "blender")
)
import lib as L

key = sys.argv[-1]
assert key in ("E1", "E2", "E3", "E4", "E5")
random.seed(147 + int(key[1]))
u = random.uniform
pick = random.choice


def vec(a, r, z=0):
    return V((r * cos(a), r * sin(a), z))


def jitter(d, h):
    return vec(u(0, tau), u(0, d), u(-h, h))


def pal(name, colors, glow=0.06):
    return [
        L.mat_basic(name + str(i), c, emit=c, emit_strength=glow)
        for i, c in enumerate(colors)
    ]


wood = pal(
    "Bark",
    [
        (0.085, 0.025, 0.009),
        (0.16, 0.049, 0.015),
        (0.26, 0.097, 0.027),
        (0.34, 0.139, 0.043),
    ],
)
green = pal(
    "Leaf",
    [
        (0.018, 0.083, 0.012),
        (0.053, 0.151, 0.009),
        (0.122, 0.265, 0.012),
        (0.259, 0.414, 0.018),
        (0.436, 0.57, 0.042),
    ],
    0.14,
)
pink = pal(
    "Cherry",
    [
        (0.47, 0.014, 0.078),
        (0.78, 0.041, 0.163),
        (0.98, 0.118, 0.296),
        (1, 0.29, 0.45),
        (1, 0.54, 0.641),
        (1, 0.77, 0.743),
    ],
    0.26,
)
gold = pal("Pollen", [(1, 0.52, 0.039)], 0.38)[0]
layers = {}


def face(group, m, *pts):
    v, f, ms, idx = layers.setdefault(group, ([], [], [], []))
    if m not in ms:
        ms.append(m)
    idx.append(ms.index(m))
    f.append(tuple(range(len(v), len(v) + len(pts))))
    v.extend(map(tuple, pts))


def flush():
    for name, (v, f, ms, idx) in layers.items():
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(v, [], f)
        for m in ms:
            mesh.materials.append(m)
        mesh.polygons.foreach_set("material_index", idx)
        mesh.update()
        ob = bpy.data.objects.new(name, mesh)
        L.COL.objects.link(ob)
    layers.clear()


def limb(pts, radii, n=6, mats=wood):
    last = None
    colors = [pick(mats) for _ in range(n)]
    for k, (p, r) in enumerate(zip(pts, radii)):
        t = (pts[min(k + 1, len(pts) - 1)] - pts[max(0, k - 1)]).normalized()
        if k == 0:
            a = t.orthogonal().normalized()
        b = t.cross(a).normalized()
        a = b.cross(t).normalized()
        ring = [
            p
            + (a * cos(i * tau / n) + b * sin(i * tau / n))
            * r
            * (1 + 0.09 * sin(i * 7.7))
            for i in range(n)
        ]
        if last:
            for j in range(n):
                face("Wood", colors[j], last[j - 1], last[j], ring[j], ring[j - 1])
        last = ring
    face("Wood", colors[0], *last)


def blade(p, d, w, m, group="Leaves"):
    across = V((-d.y, d.x, 0)).normalized() * w
    mid = p + d * 0.47
    ridge = mid + V((0, 0, w * 0.51))
    for side in (-1, 1):
        edge = mid + across * side
        face(group, m, p, edge, ridge)
        face(group, m, ridge, edge, p + d)


def spray(p, r, colors=green, stage=2, count=34, h=0.53):
    for j in range(count):
        a = j * 2.4 + u(-0.35, 0.35)
        t = u(0.04, 0.77)
        q = p + vec(a, r * t, r * (u(-0.32, 0.44) - 0.32 * t) * h)
        d = vec(a + u(-0.8, 0.8), r * u(0.31, 0.61), r * u(-0.24, 0.27))
        blade(
            q,
            d,
            r * u(0.092, 0.18),
            colors[max(0, min(len(colors) - 1, stage + pick([-1, 0, 0, 1])))],
        )


def flower(p, r, m):
    a = u(0, tau)
    tilt = u(-1.18, 1.18)
    x = vec(a, 1)
    y = vec(a + pi / 2, cos(tilt), sin(tilt))
    z = x.cross(y)
    for j in range(5):
        t = j * tau / 5
        axis = x * cos(t) + y * sin(t)
        w = (y * cos(t) - x * sin(t)) * r * 0.39
        c = p + axis * r * 0.65 + z * r * 0.16
        face("Blossoms", m, p, c - w, c + axis * r * 0.38 + z * r * 0.15, c + w)
    if r > 0.069:
        face(
            "Pollen",
            gold,
            *[p + vec(t * tau / 5, r * 0.28, r * 0.18) for t in range(5)],
        )


def cloud(p, r, s):
    for i in range(31):
        a = i * 2.4
        d = r * random.random() ** 0.5
        pos = p + vec(a, d, u(-0.22, 0.31) * r - 0.34 * d)
        c = min(5, max(0, s + pick([-1, 0, 0, 1, 1])))
        flower(pos, r * u(0.128, 0.229), pink[c])


def roots(p, r):
    for j in range(9):
        a = j * 2.399
        limb(
            [
                p + V((0, 0, r * 0.91)),
                p + vec(a, r * 0.96, 0.135),
                p + vec(a + 0.16, r * u(1.6, 2.4), 0.026),
            ],
            [r * 0.37, r * 0.22, 0.016],
        )


def crown(cherry):
    p = V((0, 0, 0.03))
    roots(p, 0.48)
    trunk = [
        p,
        V((-0.13, 0.06, 0.65)),
        V((0.04, 0.04, 1.38)),
        V((0.24, -0.02, 2.21)),
        V((0.14, 0.18, 3.04)),
        V((0.32, 0.16, 4.0)),
        V((0.04, 0.07, 5.15)),
    ]
    limb(trunk, [0.55, 0.411, 0.337, 0.301, 0.238, 0.16, 0.05], 13)
    for j in range(16):
        a = j * 2.4 + 0.68
        h = j / 15
        start = trunk[3 + int(h * 2.98)]
        length = (3.34 if cherry else 3.68) * (1 - 0.57 * h * h) * u(0.86, 1.1)
        near = max(0, cos(a + 0.785)) ** 4
        length *= 1 - 0.29 * near
        end = vec(a, length, 3.55 + near * (1 - h) * 1.12 + h * 2.8 + u(-0.26, 0.25))
        mid = start.lerp(end, 0.53) + vec(a + 1.57, u(-0.29, 0.29), -0.26)
        bend = start.lerp(mid, 0.54) + vec(a - 1.57, 0.14, 0.12)
        limb(
            [start, bend, mid, end],
            [0.19 - 0.076 * h, 0.147 - 0.049 * h, 0.102, 0.037],
            8,
        )
        for k in range(5):
            angle = a + (k - 2) * 0.715
            fork = mid.lerp(end, 0.26 + 0.16 * k)
            tip = end + vec(angle, u(0.42, 1.17), u(0.04, 0.87))
            joint = fork.lerp(tip, 0.51) + jitter(0.17, 0.18)
            limb([fork, joint, tip], [0.075, 0.046, 0.014])
            for v in range(4):
                q = tip + vec(angle + v * 1.76, u(0.16, 0.58), u(-0.25, 0.36))
                limb([joint, tip.lerp(q, 0.4), q], [0.024, 0.016, 0.005], 4)
                s = round(1.45 + h * 1.75 + u(-0.7, 0.74))
                if cherry:
                    cloud(q, u(0.4, 0.63), s)
                else:
                    spray(q, u(0.48, 0.78), green, s, 42, 0.86)
    if cherry:
        for i in range(152):
            a = u(0, tau)
            d = u(0.46, 3.19)
            blade(
                vec(a, d, 0.025),
                vec(a + 0.3, u(0.067, 0.17), 0.016),
                0.046,
                pick(pink[2:]),
                "Fallen petals",
            )


if key in ("E1", "E2"):
    crown(key == "E2")
if key == "E3":
    evergreen = pal(
        "Cypress",
        [
            (0.004, 0.032, 0.018),
            (0.012, 0.065, 0.016),
            (0.025, 0.121, 0.023),
            (0.061, 0.208, 0.021),
            (0.164, 0.302, 0.027),
        ],
        0.12,
    )
    for x, y, h, r in [
        (-1.65, -1.47, 6.35, 0.86),
        (-0.49, 0.47, 8.48, 1.08),
        (1.54, 1.54, 6.98, 0.86),
    ]:
        p = V((x, y, 0.018))
        limb([p, p + V((0, 0, h * 0.53)), p + V((0, 0, h))], [0.186, 0.092, 0.008])
        for i in range(230):
            f = i / 230
            a = i * 2.4
            radius = r * (0.16 + 0.84 * sin((f**0.6) * pi) ** 0.61) * (1 - 0.29 * f)
            origin = p + V((0, 0, 0.26 + f * (h - 0.69)))
            reach = radius * u(0.6, 1.06)
            top = origin + vec(a, reach, u(0.35, 0.8) * (1 - 0.41 * f))
            limb([origin, top], [0.039, 0.012], 4, evergreen[:2])
            for k in range(16):
                t = u(0.37, 1)
                pos = origin.lerp(top, t) + jitter(radius * 0.202, 0.093)
                blade(
                    pos,
                    vec(
                        a + u(-0.91, 0.91),
                        u(0.031, 0.22) * radius,
                        u(0.24, 0.68) * (1 - 0.43 * f),
                    ),
                    u(0.056, 0.136) * (1 - 0.48 * f),
                    evergreen[min(4, max(0, int(t * 3 + f + u(-1.48, 0.9))))],
                )
    white = pal("Ivory", [(0.96, 0.79, 0.53), (1, 0.95, 0.8)], 0.24)
    for cx, cy, r in [
        (-1.28, -1.34, 0.83),
        (-0.39, -1.15, 0.82),
        (0.36, -0.31, 1.04),
        (1.34, 0.59, 0.78),
        (1.69, 1.56, 0.74),
        (-0.46, 0.46, 0.74),
    ]:
        for j in range(27):
            a = j * 2.4
            f = u(0.05, 1)
            q = V((cx, cy, 0.24)) + vec(a, r * f, r * (1 - f * f) * 0.76)
            spray(q, 0.39, green, pick([1, 2, 2, 3]), 28)
            if j % 2 == 0 and cx in [-0.39, 0.36, 1.69]:
                flower(q + vec(a, 0.18, 0.18), u(0.107, 0.171), pick(white))
if key == "E4":
    willow = pal(
        "Willow",
        [
            (0.053, 0.117, 0.012),
            (0.087, 0.205, 0.009),
            (0.193, 0.307, 0.009),
            (0.31, 0.445, 0.019),
            (0.517, 0.618, 0.04),
        ],
        0.16,
    )
    root = V((-0.9, -0.85, 0.04))
    roots(root, 0.56)
    trunk = [
        root,
        V((-0.74, -0.64, 0.72)),
        V((-0.24, -0.24, 1.58)),
        V((0.28, 0.19, 2.24)),
        V((0.35, 0.17, 3.37)),
        V((0.67, 0.43, 4.52)),
    ]
    limb(trunk, [0.68, 0.54, 0.445, 0.365, 0.288, 0.128], 12)
    for j in range(16):
        a = j * 2.4
        h = j / 16
        b = trunk[3 + int(h * 2.95)]
        c = vec(a, u(1.43, 2.82) * (1 - 0.62 * h), 4.93 + 1.66 * h) + V((0.47, 0.38, 0))
        mid = b.lerp(c, 0.61) + jitter(0.42, 0.28)
        limb([b, mid, c], [0.184, 0.107, 0.041], 7)
        spray(c, 0.68, willow, 3, 50)
        for k in range(9):
            t = a + u(-0.82, 0.82)
            l = u(0.94, 1.88)
            length = u(2.42, 4.35) * (1 - 0.46 * max(0, cos(t + 0.79)) ** 4)

            def drape(f):
                return (
                    c
                    + vec(
                        t,
                        l * (1 - (1 - f) ** 4),
                        0.52 * sin(f * pi * 1.72) - length * f**1.67,
                    )
                    + vec(t + pi / 2, 0.12 * sin(7 * f + j), 0)
                )

            limb(
                [drape(i / 10) for i in range(11)],
                [0.028 - 0.002 * i for i in range(11)],
                4,
                willow[:2],
            )
            for v in range(42):
                f = v / 42
                p = drape(f)
                blade(
                    p,
                    vec(t + v * 2.4, u(0.09, 0.27), u(-0.47, -0.23)),
                    u(0.039, 0.081),
                    willow[min(4, max(0, int(3.9 - 2.45 * f + u(-1.27, 1.45))))],
                )
if key == "E5":
    rose = pal(
        "Crimson",
        [
            (0.25, 0.002, 0.013),
            (0.61, 0.003, 0.038),
            (0.98, 0.018, 0.116),
            (1, 0.167, 0.279),
        ],
        0.21,
    )
    lilac = pal(
        "Wisteria",
        [
            (0.196, 0.024, 0.313),
            (0.42, 0.071, 0.604),
            (0.693, 0.2, 0.873),
            (0.881, 0.442, 0.982),
        ],
        0.25,
    )
    stone = pal(
        "Limestone", [(0.45, 0.281, 0.169), (0.71, 0.538, 0.381), (0.82, 0.687, 0.503)]
    )

    def post(x, y):
        for z, w, h, m in [
            (0, 0.69, 0.22, 1),
            (0.22, 0.57, 0.53, 0),
            (0.75, 0.63, 0.12, 2),
            (0.87, 0.41, 2.06, 1),
            (2.93, 0.53, 0.13, 0),
            (3.06, 0.68, 0.18, 2),
        ]:
            L.box(
                x - w / 2,
                y - w / 2,
                z,
                x + w / 2,
                y + w / 2,
                z + h,
                stone[m],
                bevel=0.024,
                name="Pier",
            )

    def rosehead(p, r):
        for j in range(15):
            a = j * 2.4
            d = 1 - j / 19
            n = V((0.57, -0.6, 0.57))
            s = V((0.707, 0.707, 0))
            t = n.cross(s)
            v = s * cos(a) + t * sin(a)
            w = (t * cos(a) - s * sin(a)) * r * d * 0.57
            tip = p + v * r * d + n * r * (0.39 + j * 0.032)
            face("Roses", rose[1 + j % 3], p, tip - w, tip + n * 0.03, tip + w)

    for x in [-2.26, 2.26]:
        for y in [-0.71, 0.71]:
            post(x, y)
            vine = [
                V((x, y, z * 0.195)) + vec(z * 0.79, 0.317, 0.01) for z in range(19)
            ]
            limb(vine, [0.052] * 19, 5)
            for i, p in enumerate(vine):
                spray(p, 0.318, green, 1 + (i % 3), 17)
                if i % 4 == 0 and x < 0:
                    rosehead(p + V((0.126, -0.193, 0.05)), 0.184)
        for i in range(21):
            spray(V((x, 0, 0.33)) + jitter(0.83, 0.23), u(0.32, 0.54), green, 2, 24)
    for y in [-0.71, 0.71]:
        L.box(
            -2.87,
            y - 0.11,
            3.24,
            2.87,
            y + 0.11,
            3.49,
            wood[2],
            bevel=0.028,
            name="Beam",
        )
    for j in range(10):
        x = -2.7 + j * 0.6
        L.box(
            x - 0.08,
            -1.15,
            3.49,
            x + 0.08,
            1.15,
            3.64,
            wood[1],
            bevel=0.02,
            name="Lath",
        )
    for j in range(129):
        p = V((u(-2.76, 2.77), u(-1.13, 1.1), u(3.48, 3.89)))
        spray(p, u(0.362, 0.56), green, pick([1, 2, 2, 3]), 28)
    for j in range(25):
        p = V((u(-2.68, 0.52), u(-1.27, -1.05), u(3.39, 3.96)))
        rosehead(p, u(0.143, 0.217))
    for i in range(40):
        x = u(0.35, 2.88)
        y = pick([-1.09, 1.05]) + u(-0.22, 0.21)
        length = u(0.55, 1.63)
        for j in range(32):
            f = j / 32
            a = j * 2.4
            p = V((x, y, 3.77 - length * f)) + vec(a, 0.13 * (1 - 0.79 * f))
            flower(
                p, (0.118 - 0.07 * f), pick(lilac[1:]) if f < 0.54 else pick(lilac[:3])
            )
if key in ("E1", "E4"):
    foot = root if key == "E4" else V((0, 0, 0.02))
    shale = pal(
        "River stone",
        [(0.204, 0.145, 0.122), (0.261, 0.226, 0.194), (0.462, 0.359, 0.248)],
    )
    for i in range(7):
        p = foot + vec(1.34 + i * 0.31, u(0.69, 1.28))
        r = u(0.191, 0.49)
        bpy.ops.mesh.primitive_ico_sphere_add(
            subdivisions=1, radius=r, location=p + V((0, 0, r * 0.27))
        )
        ob = bpy.context.object
        ob.name = "Weathered stone"
        ob.scale = (1.34, 0.83, 0.66)
        for m in shale:
            ob.data.materials.append(m)
        for f in ob.data.polygons:
            f.material_index = 2 if f.normal.z > 0.56 else pick([0, 1])
    for j in range(23):
        p = foot + vec(j * 2.39, u(0.68, 1.23))
        for k in range(14):
            a = k * 2.399
            blade(
                p + vec(a, 0.07),
                vec(a, u(0.12, 0.48), u(0.17, 0.61) if key == "E4" else u(0.09, 0.31)),
                0.051,
                pick(green[1:]),
                "Grass",
            )
        if j % 3 == 0:
            p = foot + vec(j * 2.39, 1.28, 0.19)
            spray(p, 0.42, green, 2, 20)
            for i in range(6):
                flower(
                    p + vec(i * 2.39, 0.225, u(0.11, 0.35)),
                    u(0.086, 0.161),
                    pick(pink[1:4]) if key == "E1" else pick(pink[4:]),
                )

flush()
target = base / (key + ".png")
L.setup_render(str(target), samples=16, mode="sprite", margin=0.62, px_per_m=40)
s = L.S
s.cycles.max_bounces = 3
s.view_settings.exposure = 0.67
s.render.image_settings.color_mode = "RGBA"
s.render.filepath = "//" + target.name
s["reference"] = "DEC-E1 / " + key
s["status"] = "PENDING_OWNER_REVIEW"
s["sheet_sha256"] = "f78233d067a701e8fb4940bf8d280d9dd0016754c6e74c51e374cb3ba55e2c29"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(target.with_suffix(".blend")), compress=True)
s.render.filepath = str(target)
L.render()
