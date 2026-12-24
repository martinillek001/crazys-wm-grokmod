"""DEC-A2 street furniture. Shared stone, metal and flower vocabulary from DEC-A1."""

from pathlib import Path
import bpy, sys, random
from math import pi, tau, cos, sin, sqrt
from mathutils import Vector as V, Matrix

base = Path(__file__).resolve().parent
sys.path.insert(
    0, str(base if (base / "lib.py").exists() else base.parents[2] / "blender")
)
import lib as L

key = sys.argv[-1]
assert key in "A2-1b A2-1c A2-2a A2-2b A2-3a A2-3b A2-3c A2-4 A2-5a A2-5b".split()
random.seed(713)
u = random.uniform
pick = random.choice
mat = L.mat_basic
stone = mat("Carrara", (0.93, 0.79, 0.64))
shade = mat("Honey limestone", (0.64, 0.39, 0.255))
light = mat("Pearl", (0.99, 0.88, 0.72))
trim = mat("Sienna", (0.35, 0.149, 0.08))
gold = mat("Gilt", (0.95, 0.47, 0.074), 0.29, 0.49)
slate = mat("Blue enamel", (0.06, 0.16, 0.34), 0.35, 0.17)
blue = mat("Sky enamel", (0.14, 0.32, 0.54), 0.37, 0.14)
water = mat("Azure", (0.016, 0.27, 0.68), 0.2, 0.23, (0.04, 0.23, 0.7), 0.38)
foam = mat("Foam", (0.55, 0.93, 1), 0.23, 0, (0.37, 0.78, 1), 0.68)
leaf = [
    mat("Foliage" + str(i), c)
    for i, c in enumerate(
        [
            (0.041, 0.114, 0.009),
            (0.14, 0.32, 0.009),
            (0.31, 0.52, 0.021),
            (0.53, 0.68, 0.054),
        ]
    )
]
rose = [
    mat("Rose" + str(i), c)
    for i, c in enumerate(
        [(0.61, 0.009, 0.085), (0.97, 0.046, 0.2), (1, 0.22, 0.39), (1, 0.51, 0.58)]
    )
]
lilac = [
    mat("Wisteria" + str(i), c)
    for i, c in enumerate([(0.25, 0.028, 0.37), (0.5, 0.081, 0.72), (0.82, 0.35, 1)])
]
group = "Plinth"
parts = {}


def polar(a, r, z=0):
    return V((cos(a) * r, sin(a) * r, z))


def mesh(v, f, m, smooth=True):
    vs, fs = parts.setdefault((group, m, smooth), ([], []))
    n = len(vs)
    vs.extend(v)
    fs.extend([i + n for i in face] for face in f)


def join(rows, m, smooth=True):
    n = len(rows[0])
    f = []
    for j in range(len(rows) - 1):
        for i in range(n):
            a = j * n + i
            b = j * n + (i + 1) % n
            f.append((a, b, b + n, a + n))
    k = n * (len(rows) - 1)
    f.extend([list(reversed(range(n))), list(range(k, k + n))])
    mesh(sum(rows, []), f, m, smooth)


def loft(profile, m=stone, n=36, fold=0):
    rows = []
    for x, y, z, w, d in profile:
        row = []
        for i in range(n):
            a = tau * i / n
            fac = 1 + fold * cos(10 * a + z)
            row.append((x + w * cos(a) * fac, y + d * sin(a) * fac, z))
        rows.append(row)
    join(rows, m)


def lathe(x, y, rz, m, n=48):
    loft([(x, y, z, r, r) for r, z in rz], m, n)


def band(x, y, z, r, h, m):
    lathe(
        x,
        y,
        [(r * 0.97, z), (r, z + h * 0.22), (r, z + h * 0.83), (r * 0.97, z + h)],
        m,
    )


def orb(p, w, d, h, m=stone, axis=(0, 0, 1), n=18):
    q = V(axis).to_track_quat("Z", "Y")
    rows = []
    for j in range(n // 2 + 1):
        b = pi * (j / (n // 2) - 0.5) * 0.999
        rows.append(
            [
                V(p)
                + q
                @ V(
                    (
                        w * cos(b) * cos(i * tau / n),
                        d * cos(b) * sin(i * tau / n),
                        h * sin(b),
                    )
                )
                for i in range(n)
            ]
        )
    join(rows, m)


def bar(p, q, w, m=stone, d=None):
    a, b = V(p), V(q)
    orb((a + b) * 0.5, w, d or w, (a - b).length * 0.55 + w * 0.34, m, b - a)


def line(points, r, m, n=10):
    pts = list(map(V, points))
    rows = []
    side = V((1, 0, 0))
    for j, p in enumerate(pts):
        axis = (pts[min(j + 1, len(pts) - 1)] - pts[max(j - 1, 0)]).normalized()
        if abs(axis.dot(side)) > 0.96:
            side = axis.orthogonal()
        side = (side - axis * side.dot(axis)).normalized()
        v = axis.cross(side)
        t = r[j] if isinstance(r, list) else r
        rows.append(
            [p + t * (side * cos(i * tau / n) + v * sin(i * tau / n)) for i in range(n)]
        )
    join(rows, m)


def cube(x, y, z, w, d, h, m):
    o = L.box(
        x - w / 2,
        y - d / 2,
        z,
        x + w / 2,
        y + d / 2,
        z + h,
        m,
        bevel=min(0.042, h * 0.2, w * 0.15, d * 0.15),
        name=group,
    )


def bouquet(p, r):
    p = V(p)
    for i in range(78):
        a = i * 2.4
        b = u(0, 1.3)
        v = polar(a, sin(b), cos(b))
        orb(p + v * r * 0.74, r * 0.19, r * 0.115, r * 0.43, pick(leaf), v, 8)
    for i in range(16):
        a = i * 2.4
        b = 0.29 * sqrt(i)
        v = polar(a, sin(b), cos(b))
        c = p + v * r * 1.08
        idx = pick([0, 0, 1, 2])
        orb(c, r * 0.2, r * 0.18, r * 0.16, rose[idx], v, 10)
        for j in range(5):
            q = polar(j * tau / 5, r * 0.108, r * 0.08)
            orb(
                c + v.to_track_quat("Z", "Y") @ q,
                r * 0.098,
                r * 0.085,
                r * 0.101,
                rose[idx + 1],
                v,
                8,
            )
        orb(c + v * 0.166 * r, r * 0.055, r * 0.055, r * 0.055, gold, n=8)


iron = mat("Forged bronze", (0.081, 0.036, 0.024), 0.34, 0.34)
brass = mat("Antique brass", (0.53, 0.227, 0.052), 0.36, 0.41)
wood = mat("Oiled chestnut", (0.49, 0.169, 0.054))
oak = mat("Oak highlight", (0.71, 0.291, 0.083))
glass = mat("Lantern panes", (1, 0.64, 0.19), 0.19, 0.02, (1, 0.433, 0.075), 3.7)


def curl(x, y, z, r, side=1):
    line(
        [
            (
                x + side * r * (1 - t * 0.81) * cos(t * tau * 1.23),
                y,
                z + r * (1 - t * 0.81) * sin(t * tau * 1.23),
            )
            for t in (j / 40 for j in range(41))
        ],
        0.032,
        brass,
    )


def pillar(x, y, h, w):
    for z, k, d, m in [
        (0, 1.22, 0.14, shade),
        (0.14, 1.12, 0.096, stone),
        (0.236, 0.91, h - 0.55, stone),
        (h - 0.314, 1, 0.088, shade),
        (h - 0.226, 1.22, 0.14, light),
        (h - 0.086, 1.144, 0.086, stone),
    ]:
        cube(x, y, z, w * k, w * k, d, m)
    for i in [-1, 1]:
        cube(x, y + i * w * 0.458, 0.321, w * 0.64, 0.034, h - 0.75, shade)
        cube(x, y + i * w * 0.48, 0.377, w * 0.49, 0.04, h - 0.86, stone)
        cube(x + i * w * 0.46, y, 0.32, 0.034, w * 0.65, h - 0.75, shade)
        cube(x + i * w * 0.48, y, 0.38, 0.04, w * 0.5, h - 0.86, stone)


def lantern(x, z):
    lathe(
        x,
        0,
        [(0.095, z - 0.205), (0.234, z - 0.112), (0.241, z - 0.033), (0.196, z)],
        iron,
        8,
    )
    band(x, 0, z - 0.072, 0.241, 0.046, gold)
    lathe(x, 0, [(0.185, z), (0.287, z + 0.612)], glass, 6)
    for j in range(6):
        a = j * pi / 3
        line(
            [
                polar(a, 0.199, z) + V((x, 0, 0)),
                polar(a, 0.311, z + 0.624) + V((x, 0, 0)),
            ],
            0.032,
            iron,
        )
    lathe(
        x,
        0,
        [(0.359, z + 0.587), (0.386, z + 0.659), (0.18, z + 0.789), (0.077, z + 0.871)],
        iron,
        6,
    )
    lathe(x, 0, [(0.394, z + 0.645), (0.388, z + 0.68)], gold, 6)
    for j in range(6):
        a = j * pi / 3
        line(
            [polar(a, 0.361, z + 0.68) + V((x, 0, 0)), V((x, 0, z + 0.891))],
            0.017,
            brass,
        )
    orb((x, 0, z + 0.892), 0.079, 0.079, 0.102, gold)
    L.point_light(x, -0.3, z + 0.19, 12, (1, 0.47, 0.12), 0.34)


if key == "A2-1b":
    group = "Fluted standard"
    lathe(
        0,
        0,
        [
            (0.256, 0),
            (0.256, 0.114),
            (0.183, 0.179),
            (0.118, 0.829),
            (0.079, 0.927),
            (0.061, 2.911),
            (0.133, 3),
        ],
        iron,
    )
    for z, r, h in [
        (0.118, 0.248, 0.055),
        (0.792, 0.151, 0.078),
        (0.92, 0.107, 0.041),
        (2.735, 0.095, 0.063),
        (2.881, 0.122, 0.054),
    ]:
        band(0, 0, z, r, h, gold)
    for j in range(10):
        line(
            [polar(j * tau / 10, 0.179, 0.172), polar(j * tau / 10, 0.12, 0.797)],
            0.016,
            brass,
        )
    lantern(0, 3.064)
if key == "A2-1c":
    group = "Pilaster and pendant"
    pillar(0.56, 0, 3.44, 0.573)
    cube(0.251, 0, 2.24, 0.104, 0.284, 1.029, iron)
    line(
        [
            (0.239, 0, 2.42),
            (0.056, 0, 2.711),
            (-0.167, 0, 3.04),
            (-0.38, 0, 3.188),
            (-0.641, 0, 3.167),
        ],
        0.058,
        iron,
    )
    line(
        [
            (0.266, 0, 3.109),
            (-0.129, 0, 3.22),
            (-0.504, 0, 3.235),
            (-0.697, 0, 3.201),
            (-0.776, 0, 3.1),
            (-0.776, 0, 2.956),
        ],
        0.06,
        iron,
    )
    curl(0.032, 0, 3.007, 0.161)
    for z in [2.335, 3.123]:
        orb((0.203, -0.12, z), 0.052, 0.049, 0.052, gold)
    lantern(-0.776, 2.036)
    orb((-0.776, 0, 1.791), 0.071, 0.071, 0.122, gold)
if key.startswith("A2-2"):
    ornate = key.endswith("a")
    w = 2.76 if ornate else 2.12
    group = "Slats"
    for j in range(4):
        cube(0, j * 0.171 - 0.257, 0.51, w, 0.157, 0.091, oak if j % 2 else wood)
    for j in range(3):
        cube(
            0,
            0.29 + j * 0.041,
            0.661 + j * 0.181,
            w,
            0.112,
            0.166,
            wood if j % 2 else oak,
        )
        for s in [-1, 1]:
            orb(
                (s * (w * 0.5 - 0.155), 0.231 + j * 0.041, 0.735 + j * 0.181),
                0.033,
                0.021,
                0.033,
                brass,
            )
    group = "Cast ends"
    for s in [-1, 1]:
        x = s * (w / 2 - 0.155)
        for t in [-1, 1]:
            line(
                [
                    (x, 0.35 * t, 0.051),
                    (x, 0.249 * t, 0.129),
                    (x, 0.21 * t, 0.322),
                    (x, 0.273 * t, 0.48),
                ],
                0.062,
                iron,
            )
            orb((x, 0.346 * t, 0.046), 0.091, 0.102, 0.049, iron)
        line([(x, -0.346, 0.466), (x, 0.313, 0.466), (x, 0.464, 1.184)], 0.067, iron)
        if ornate:
            line(
                [
                    (x, -0.237, 0.505),
                    (x, -0.32, 0.741),
                    (x, -0.351, 0.822),
                    (x, -0.295, 0.898),
                    (x, 0.18, 0.898),
                    (x, 0.385, 1.102),
                    (x, 0.479, 1.458),
                ],
                0.061,
                iron,
            )
            line([(x, -0.27, 0.948), (x, 0.192, 0.948), (x, 0.38, 1.15)], 0.022, gold)
            orb((x, 0.48, 1.462), 0.08, 0.08, 0.096, brass)
            line(
                [
                    (s * t * abs(x), 0.454, 1.359 + 0.383 * cos(t * pi * 0.5) ** 2)
                    for t in [i / 21 for i in range(22)]
                ],
                0.063,
                iron,
            )
            for j in range(2):
                curl(
                    s * (0.408 + j * 0.417),
                    0.428,
                    1.389 - 0.11 * j,
                    0.167 - 0.046 * j,
                    s,
                )
            bar((s * 0.128, 0.413, 1.232), (s * 0.307, 0.414, 1.529), 0.043, gold)
    if ornate:
        for j in range(8):
            orb(
                (0.128 * cos(j * pi / 4), 0.381, 1.482 + 0.128 * sin(j * pi / 4)),
                0.076,
                0.042,
                0.076,
                gold,
            )
        orb((0, 0.341, 1.482), 0.089, 0.046, 0.09, brass)
        cube(0, 0.445, 1.176, w - 0.319, 0.082, 0.065, iron)


def vine(p, h):
    for j in range(14):
        t = j / 14
        r = 0.094 * (1 - 0.83 * t)
        orb(V(p) + polar(j * 2.39, r * 0.75, -t * h), r, r, r * 1.29, pick(lilac), n=8)


def greens(p, r, count):
    for j in range(count):
        v = polar(j * 2.399, u(0.36, 1), u(-0.35, 0.67))
        orb(V(p) + v * r, r * 0.216, r * 0.114, r * 0.483, pick(leaf), v, 8)


if key == "A2-3a":
    group = "Rose tazza"
    pillar(0, 0, 1.147, 0.744)
    lathe(
        0,
        0,
        [(0.352, 1.147), (0.146, 1.315), (0.29, 1.416), (0.566, 1.61), (0.631, 1.882)],
        shade,
    )
    for i in range(22):
        a = tau * i / 22
        line(
            [
                polar(a, 0.21, 1.378),
                polar(a, 0.486, 1.538),
                polar(a, 0.583, 1.66),
                polar(a, 0.628, 1.809),
            ],
            0.046,
            stone,
        )
    band(0, 0, 1.798, 0.69, 0.113, light)
    band(0, 0, 1.762, 0.651, 0.044, gold)
    bouquet((0, 0, 1.813), 0.814)
if key == "A2-3b":
    group = "Garden trough"
    for z, w, d, h, m in [
        (0, 2.42, 1.18, 0.16, shade),
        (0.16, 2.33, 1.07, 0.124, light),
        (0.284, 2.216, 0.959, 0.62, stone),
        (0.901, 2.356, 1.065, 0.125, shade),
        (1.026, 2.433, 1.155, 0.114, light),
    ]:
        cube(0, 0, z, w, d, h, m)
    for s in [-1, 1]:
        cube(0, s * 0.49, 0.35, 1.974, 0.043, 0.47, shade)
        cube(0, s * 0.513, 0.411, 1.846, 0.046, 0.349, light)
        for j in range(7):
            bar(
                (s * j * 0.111, -0.57, 0.464 + 0.004 * j * j),
                (s * (0.074 + j * 0.111), -0.57, 0.587 + 0.004 * j * j),
                0.035,
                brass,
            )
    for i in range(4):
        x = -0.893 + i * 0.59
        greens((x, 0, 1.234), 0.49, 92)
        for j in range(5):
            vine((x + u(-0.212, 0.211), -0.598, 1.48), u(0.32, 0.888))
        for j in range(3):
            vine((x + u(-0.212, 0.211), 0.592, 1.39), u(0.31, 0.73))
if key == "A2-3c":
    group = "Terracotta"
    lathe(
        0,
        0,
        [
            (0.322, 0),
            (0.362, 0.091),
            (0.336, 0.17),
            (0.479, 0.438),
            (0.507, 0.721),
            (0.453, 0.788),
        ],
        wood,
    )
    for j in range(16):
        a = j * pi / 8
        line(
            [polar(a, 0.328, 0.132), polar(a, 0.49, 0.466), polar(a, 0.496, 0.692)],
            0.026,
            oak,
        )
    band(0, 0, 0.662, 0.557, 0.128, oak)
    band(0, 0, 0.632, 0.523, 0.048, brass)
    bouquet((0, 0, 0.751), 0.661)
if key == "A2-4":
    group = "Wisteria walk"
    for s in [-1, 1]:
        for t in [-1, 1]:
            x, y = 2.024 * s, 1.235 * t
            pillar(x, y, 3.248, 0.444)
            line(
                [
                    V((x, y, 0.081 + j * 0.121)) + polar(j * 0.286, 0.342)
                    for j in range(28)
                ],
                0.052,
                trim,
            )
            for j in range(31):
                greens(V((x, y, 0.137 + j * 0.102)) + polar(j * 0.286, 0.343), 0.162, 5)
        cube(0, 1.235 * s, 3.243, 5.138, 0.244, 0.269, wood)
        cube(0, 1.235 * s, 3.296, 5.16, 0.259, 0.041, oak)
    for j in range(10):
        cube(-2.358 + 0.524 * j, 0, 3.498, 0.164, 3.487, 0.192, wood)
    for j in range(9):
        x = -2.24 + 0.56 * j
        for i in range(5):
            greens(
                (x, -1.424 + 0.712 * i, 3.719 + u(-0.134, 0.134)),
                0.418 if i in (0, 4) else 0.335,
                35,
            )
        for t in [-1, 1]:
            for i in range(5):
                vine((x + u(-0.248, 0.248), t * u(1.59, 1.823), 3.793), u(0.571, 1.354))
    for i in range(28):
        vine((pick([-2.47, 2.47]), u(-1.36, 1.36), 3.744), u(0.46, 1.21))
if key.startswith("A2-5"):
    group = "Garden boundary"
    stonework = key.endswith("a")
    for s in [-1, 1]:
        x = s * 1.778
        pillar(x, 0, 1.884, 0.514)
        if stonework:
            band(x, 0, 1.884, 0.17, 0.091, shade)
            orb((x, 0, 2.094), 0.18, 0.18, 0.18, stone)
        else:
            band(x, 0, 1.88, 0.313, 0.12, shade)
            bouquet((x, 0, 1.99), 0.454)
    for z, w, h, m in [
        (0, 0.421, 0.131, shade),
        (0.131, 0.342, 0.275, stone),
        (0.406, 0.418, 0.098, light),
        (1.393, 0.362, 0.09, shade),
        (1.483, 0.431, 0.135, light),
    ]:
        cube(0, 0, z, 3.552, w, h, m)
    if stonework:
        for j in range(7):
            x = -1.321 + j * 0.44
            lathe(
                x,
                0,
                [
                    (0.149, 0.501),
                    (0.148, 0.59),
                    (0.088, 0.638),
                    (0.142, 0.78),
                    (0.147, 0.872),
                    (0.078, 1.17),
                    (0.064, 1.245),
                    (0.139, 1.33),
                    (0.139, 1.414),
                ],
                stone,
            )
            band(x, 0, 1.284, 0.111, 0.044, shade)
    else:
        for z in [0.512, 1.33]:
            cube(0, 0, z, 3.188, 0.106, 0.066, iron)
        for j in range(5):
            x = (j - 2) * 0.608
            cube(x, 0, 0.548, 0.046, 0.065, 0.824, iron)
            for s in [-1, 1]:
                curl(x + s * 0.141, 0, 0.813, 0.148, s)
                line(
                    [
                        (x, 0, 0.664),
                        (x + s * 0.284, 0, 1.124),
                        (x + s * 0.232, 0, 1.281),
                        (x + s * 0.121, 0, 1.194),
                    ],
                    0.034,
                    iron,
                )
            orb((x, 0, 1.257), 0.066, 0.062, 0.1, gold)
rot = Matrix.Rotation(0.39, 4, "Z")
for (label, m, smooth), (v, f) in parts.items():
    ob = L.poly(v, f, m, label + " | " + m.name)
    if smooth:
        ob.data.polygons.foreach_set("use_smooth", [True] * len(f))
for ob in list(L.COL.objects):
    ob.matrix_world = rot @ ob.matrix_basis
bpy.context.view_layer.update()
path = base / (key + ".png")
L.setup_render(str(path), samples=16, mode="sprite", margin=0.65, px_per_m=40)
s = L.S
s.cycles.max_bounces = 4
s.view_settings.exposure = 0.66
s.render.image_settings.color_mode = "RGBA"
s.render.filepath = "//" + path.name
s["reference"] = "DEC-A2 / " + key
s["sheet_sha256"] = "7cc459bb7f7e07fcf03eb2e59e772d760989e19ac9c7ac185f8744eb1beb5215"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(path.with_suffix(".blend")), compress=True)
s.render.filepath = str(path)
L.render()
