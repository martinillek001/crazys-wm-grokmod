"""DEC-D fortification studies for Blender 4.5.17. Primitives and brass lantern from DEC-A2."""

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
assert key in ("D1", "D2", "D3", "D4", "D5")
random.seed(713)
u = random.uniform
pick = random.choice
mat = L.mat_basic
stone = mat("Carrara", (0.93, 0.79, 0.64))
shade = mat("Honey limestone", (0.64, 0.39, 0.255))
light = mat("Pearl", (0.99, 0.88, 0.72))
trim = mat("Sienna", (0.35, 0.149, 0.08))
gold = mat("Gilt", (0.95, 0.47, 0.074), 0.29, 0.49)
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


iron = mat("Forged bronze", (0.081, 0.036, 0.024), 0.34, 0.34)
brass = mat("Antique brass", (0.53, 0.227, 0.052), 0.36, 0.41)
wood = mat("Oiled chestnut", (0.49, 0.169, 0.054))
oak = mat("Oak highlight", (0.71, 0.291, 0.083))
glass = mat("Lantern panes", (1, 0.64, 0.19), 0.19, 0.02, (1, 0.433, 0.075), 3.7)


def lantern(x, z, y):
    lathe(
        x,
        y,
        [(0.095, z - 0.205), (0.234, z - 0.112), (0.241, z - 0.033), (0.196, z)],
        iron,
        8,
    )
    band(x, y, z - 0.072, 0.241, 0.046, gold)
    lathe(x, y, [(0.185, z), (0.287, z + 0.612)], glass, 6)
    for j in range(6):
        a = j * pi / 3
        line(
            [
                polar(a, 0.199, z) + V((x, y, 0)),
                polar(a, 0.311, z + 0.624) + V((x, y, 0)),
            ],
            0.032,
            iron,
        )
    lathe(
        x,
        y,
        [(0.359, z + 0.587), (0.386, z + 0.659), (0.18, z + 0.789), (0.077, z + 0.871)],
        iron,
        6,
    )
    lathe(x, y, [(0.394, z + 0.645), (0.388, z + 0.68)], gold, 6)
    for j in range(6):
        a = j * pi / 3
        line(
            [polar(a, 0.361, z + 0.68) + V((x, y, 0)), V((x, y, z + 0.891))],
            0.017,
            brass,
        )
    orb((x, y, z + 0.892), 0.079, 0.079, 0.102, gold)
    L.point_light(x, y - 0.29, z + 0.23, 17, (1, 0.46, 0.12), 0.37)


group = "Rigging"
tar = mat("Pitch", (0.042, 0.019, 0.016))
walnut = mat("Walnut", (0.203, 0.057, 0.024))
red = mat("Carmine velvet", (0.62, 0.012, 0.042))
ruby = mat("Crimson folds", (0.29, 0.006, 0.02))
greens = [
    mat("Leaves " + str(i), v)
    for i, v in enumerate(
        [(0.054, 0.16, 0.022), (0.19, 0.36, 0.032), (0.39, 0.55, 0.045)]
    )
]
pink = [
    mat("Briar " + str(i), v)
    for i, v in enumerate([(0.8, 0.045, 0.18), (1, 0.33, 0.51), (1, 0.74, 0.61)])
]
ash = [
    mat("Rose ashlar " + str(i), (a, a * 0.68, a * 0.51))
    for i, a in enumerate([0.63, 0.69, 0.76, 0.82, 0.86])
]
clay = [
    mat("Fired tiles " + str(i), v)
    for i, v in enumerate(
        [(0.41, 0.037, 0.019), (0.64, 0.082, 0.036), (0.77, 0.15, 0.062)]
    )
]
grout = mat("Mortar", (0.33, 0.171, 0.12))
group = "Stone"


def bush(x, y, z, r):
    for i in range(52):
        a = i * 2.4
        h = i / 52
        w = r * sqrt(1 - h * h)
        p = V((x, y, z)) + polar(a, w, r * h)
        orb(p, 0.25 * r, 0.24 * r, 0.28 * r, pick(greens), n=8)
        if i % 3 == 0:
            p += polar(a, 0.15 * r, 0.18 * r)
            for j in range(5):
                orb(
                    p + polar(j * tau / 5, r * 0.087),
                    r * 0.095,
                    r * 0.095,
                    r * 0.107,
                    pink[i % 2 if j == 0 else (i // 3) % 3],
                    n=7,
                )
            orb(p + V((0, 0, r * 0.09)), 0.05 * r, 0.05 * r, 0.055 * r, gold, n=6)


def flag(x, y, z, w, h):
    for k, (m, b) in enumerate([(gold, 1), (red, 0.91)]):
        pts = [
            (x + a * w * b, y - 0.02 * k, z - c * h * b - 0.04 * k)
            for a, c in [(-0.5, 0), (0.5, 0), (0.5, 1), (0, 0.81), (-0.5, 1)]
        ]
        mesh(pts, [(0, 1, 3), (1, 2, 3), (0, 3, 4)], m, False)
    line([(x - w * 0.61, y, z), (x + w * 0.61, y, z)], 0.048, brass)
    for t in [-1, 1]:
        orb((x + t * w * 0.61, y, z), 0.092, 0.092, 0.092, gold)
    p = V((x, y - 0.068, z - 0.42 * h))
    for i in range(6):
        a = i * tau / 6
        orb(p + V((cos(a), 0, sin(a))) * w * 0.17, w * 0.078, 0.045, w * 0.078, gold)
    orb(p, w * 0.099, 0.057, w * 0.099, gold)
    for t in [-1, 1]:
        line(
            [
                (x + t * w * 0.39, y - 0.044, z - 0.06),
                (x + t * w * 0.39, y - 0.044, z - h * 0.81),
            ],
            0.015,
            gold,
        )


def wall(x, w, d, z, n):
    cube(x, 0, 0, w - 0.04, d - 0.08, z, grout)
    for i in range(n):
        l = -w / 2
        while l < w / 2 - 0.01:
            r = min(w / 2, l + (0.57 if i % 2 and l == -w / 2 else 1.14))
            if w / 2 - r < 0.25:
                r = w / 2
            cube(
                x + (l + r) / 2,
                0,
                i * z / n,
                r - l - 0.012,
                d,
                z / n - 0.009,
                pick(ash),
            )
            l = r
    for t, b, h in [
        (0, 0.33, 0.42),
        (0.42, 0.2, 0.17),
        (z - 0.42, 0.15, 0.15),
        (z - 0.27, 0.34, 0.27),
    ]:
        cube(x, 0, t, w, d + b, h, stone if t else shade)


def merlons(x, w, d, z, n):
    for i in range(n):
        xx = x - w / 2 + w * (i + 0.5) / n
        cube(xx, 0, z, w / n * 0.58, d, 0.75, pick(ash))
        cube(xx, 0, z + 0.75, w / n * 0.62, d + 0.06, 0.13, stone)


def roof(x, r, z, h):
    for j in range(7):
        a = r * (1 - j / 7)
        b = r * (1 - (j + 1) / 7)
        L.cyl(
            x,
            0,
            z + h * j / 7,
            z + h * (j + 1) / 7 + 0.04,
            a + 0.07,
            clay[j % 3],
            verts=16,
            r2=b,
        )
    for j in range(8):
        a = tau * j / 8
        line([polar(a, r + 0.08, z) + V((x, 0, 0)), (x, 0, z + h)], 0.068, clay[2])
    lathe(
        x,
        0,
        [
            (0.18, z + h - 0.14),
            (0.22, z + h),
            (0.091, z + h + 0.22),
            (0.015, z + h + 0.56),
        ],
        gold,
    )


def tower(x, r, z, open_top):
    L.cyl(x, 0, 0, z, r - 0.05, grout, verts=32)
    for j in range(14):
        for i in range(14):
            a = tau * (i + 0.5 * (j % 2)) / 14
            rows = [
                [
                    V((x, 0, k)) + polar(a + t * tau / 14, b)
                    for t, b in [
                        (-0.495, r - 0.21),
                        (-0.495, r + 0.053),
                        (0.495, r + 0.053),
                        (0.495, r - 0.21),
                    ]
                ]
                for k in (z * j / 14, z * (j + 1) / 14 - 0.014)
            ]
            join(rows, pick(ash), False)
    for h, b, t in [
        (0, 0.27, 0.39),
        (0.39, 0.18, 0.7),
        (1.09, 0.24, 0.18),
        (z - 1, 0.12, 0.17),
        (z - 0.33, 0.37, 0.31),
        (z, 0.43, 0.13),
    ]:
        band(x, 0, h, r + b, t, stone if h else shade)
    for i in range(12):
        a = i * tau / 12
        p = polar(a, r + 0.144, z - 0.99) + V((x, 0, 0))
        L.cyl(p.x, p.y, p.z, z - 0.3, 0.115, stone, verts=6, r2=0.246)
    for a in [-pi / 4, 0, pi / 2, pi]:
        p = polar(a, r + 0.066, z * 0.58) + V((x, 0, 0))
        line([p, p + V((0, 0, 0.81))], 0.106, tar, 8)
    flag(x, -r - 0.113, z - 1.11, 1.31 if open_top else 1.08, z * 0.52)
    if open_top:
        for i in range(10):
            p = polar(i * tau / 10, r + 0.06, z + 0.1) + V((x, 0, 0))
            L.cyl(p.x, p.y, p.z, z + 2.03, 0.14, walnut, verts=8)
            for sign in [-1, 1]:
                line(
                    [
                        p + V((0, 0, 1.21)),
                        p + polar(i * tau / 10 + pi / 2, sign * 0.59, 1.91),
                    ],
                    0.081,
                    wood,
                )
        L.cyl(x, 0, z + 0.13, z + 0.72, r + 0.22, stone, verts=32)
        band(x, 0, z + 0.72, r + 0.28, 0.14, wood)
        lantern(x, z + 1.12, -0.56 * r)
    else:
        L.cyl(x, 0, z + 0.13, z + 1.53, r + 0.2, stone, verts=24)
        for i in range(10):
            p = polar(i * tau / 10, r + 0.212, z + 0.38) + V((x, 0, 0))
            line([p, p + V((0, 0, 0.77))], 0.096, tar)
    top = z + (2.02 if open_top else 1.52)
    band(x, 0, top - 0.12, r + 0.51, 0.21, walnut)
    roof(x, r + 0.68, top + 0.07, r * 0.86)


def arch(x, y, d, r, z, top):
    # Wedge stones and solid infill above an open arch.
    for i in range(19):
        a = i * pi / 19
        b = (i + 1) * pi / 19
        for outer in [True, False]:

            def pt(q, k):
                return (x + cos(q) * k, z + sin(q) * k)

            R = r + 0.39
            if outer:
                pts = [pt(a, R), pt(b, R), (x + cos(b) * R, top), (x + cos(a) * R, top)]
            else:
                pts = [
                    pt(a + 0.002, r),
                    pt(b - 0.002, r),
                    pt(b - 0.002, R),
                    pt(a + 0.002, R),
                ]
            e = d / 2 + (0 if outer else 0.15 if i != 9 else 0.23)
            join(
                [[(xx, y + t, zz) for xx, zz in pts] for t in [-e, e]],
                pick(ash) if outer else (light if i % 2 else stone),
                False,
            )


def rail(x, y, z, n):
    cube(x, y, z, n, 0.41, 0.17, stone)
    cube(x, y, z + 0.92, n, 0.45, 0.16, light)
    for j in range(round(n / 0.47)):
        t = x - n / 2 + (j + 0.5) * n / round(n / 0.47)
        lathe(
            t,
            y,
            [
                (0.14, z + 0.17),
                (0.14, z + 0.23),
                (0.07, z + 0.31),
                (0.133, z + 0.52),
                (0.071, z + 0.74),
                (0.123, z + 0.91),
            ],
            stone,
            10,
        )


def post(x, y, z, flowers=False):
    for b, w, h in [
        (0, 0.8, 0.19),
        (0.19, 0.63, 1.04),
        (1.23, 0.84, 0.16),
        (1.39, 0.7, 0.085),
    ]:
        cube(x, y, z + b, w, w, h, stone if b != 0.19 else pick(ash))
    if flowers:
        lathe(
            x,
            y,
            [(0.26, z + 1.48), (0.18, z + 1.58), (0.43, z + 1.89), (0.45, z + 1.95)],
            shade,
        )
        bush(x, y, z + 1.95, 0.57)


if key == "D1":
    wall(0, 12, 2.2, 7, 13)
    merlons(0, 12, 2.2, 7, 10)
    for x in [-5.37, 0, 5.37]:
        wall(x, 1.23, 2.84, 7.63, 14)
        cube(x, 0, 7.63, 1.24, 2.88, 0.35, stone)
    for x in [-2.7, 2.7]:
        flag(x, -1.23, 6.43, 1.66, 3.98)
        bush(x - 1, -1.46, 0.21, 0.76)
        bush(x + 0.04, -1.54, 0.18, 0.55)
    for x in [-5.35, 5.35]:
        bush(x, -1.69, 0.2, 0.62)
elif key == "D2":
    for t in [-1, 1]:
        tower(t * 4.12, 1.52, 7.12, False)
        cube(t * 2.415, 0, 0, 0.43, 3.28, 3.47, stone)
        for i in range(6):
            cube(t * 2.415, 0, i * 0.575, 0.46, 3.38, 0.565, pick(ash))
        lantern(t * 2.7, 3.08, -1.97)
    arch(0, 0, 3, 2.2, 3.45, 6.58)
    cube(0, 0, 6.58, 6, 3.21, 0.28, stone)
    merlons(0, 6, 3, 6.86, 5)
    for i in range(20):
        x = (i - 9.5) * 0.22
        cube(
            x,
            -1.17,
            0,
            0.213,
            0.25,
            3.48 + sqrt(2.2**2 - x * x),
            pick([wood, walnut, trim]),
        )
    for t in [-1, 1]:
        cube(0.093 * t, -1.35, 0, 0.18, 0.17, 5.63, walnut)
        for z in [0.45, 3.21, 4.27]:
            w = 2.15 if z < 4 else 1.93
            cube(t * w / 2, -1.41, z, w, 0.09, 0.16, iron)
            for j in range(6):
                orb((t * (j + 0.5) * w / 6, -1.49, z + 0.08), 0.047, 0.04, 0.047, brass)
        line(
            [
                (
                    t * 0.45 + 0.19 * cos(i * tau / 24),
                    -1.56,
                    1.92 + 0.19 * sin(i * tau / 24),
                )
                for i in range(25)
            ],
            0.042,
            gold,
        )
        orb((t * 0.45, -1.49, 2.12), 0.098, 0.124, 0.091, gold)
    flag(0, -1.78, 7.49, 1.52, 1.66)
elif key == "D3":
    tower(0, 2.35, 8, True)
    for x, y in [(-1.6, -2), (2.33, -0.74), (0.88, -2.36)]:
        bush(x, y, 0.23, 0.69)
elif key == "D4":
    for x in [-6, 0, 6]:
        arch(x, 0, 5.55, 2.13, 1.07, 4.01)
        for y in [-2.57, 2.57]:
            rail(x, y, 4.35, 6)
    for x in [-9, -3, 3, 9]:
        half = abs(x) == 9
        xx = x - (0.24 if x > 0 else -0.24) if half else x
        for j in range(8):
            cube(xx, 0, j * 0.5, 0.48 if half else 0.96, 5.57, 0.5, pick(ash))
        for j in range(2):
            cube(xx, 0, j * 0.535, 0.87 if half else 1.74, 5.88, 0.53, stone)
        if not half:
            for y in [-2.58, 2.58]:
                post(x, y, 4.35)
                lantern(x, 6.01, y)
                flag(x, (-2.95 if y < 0 else 2.95), 4.21, 0.89, 2.61)
    cube(0, 0, 4, 18, 5.6, 0.35, stone)
    for i in range(20):
        for j in range(6):
            cube(
                -8.55 + i * 0.9, (j - 2.5) * 0.75, 4.35, 0.898, 0.748, 0.042, pick(ash)
            )
    for x in [-8.59, 8.59]:
        for y in [-2.57, 2.57]:
            post(x, y, 4.35)
            orb((x, y, 6.03), 0.2, 0.2, 0.22, stone)
elif key == "D5":
    for i in range(14):
        z = 0.22 * (i + 1)
        y = -3.38 + 0.4 * i
        cube(0, y, 0, 4.25, 0.4, z, ash[2])
        cube(0, y - 0.025, z - 0.08, 4.31, 0.45, 0.105, light)
        for x in [-2.19, 2.19]:
            cube(x, y, 0, 0.57, 0.4, z + 0.14, ash[1])
            lathe(
                x,
                y,
                [
                    (0.135, z + 0.09),
                    (0.084, z + 0.35),
                    (0.138, z + 0.5),
                    (0.069, z + 0.72),
                    (0.126, z + 0.97),
                ],
                stone,
                10,
            )
    cube(0, 3, 0, 4.96, 2, 3.08, ash[2])
    cube(0, 3, 3.08, 4.98, 2, 0.08, light)
    for x in [-2.19, 2.19]:
        L.beam((x, -3.38, 1.18), (x, 1.82, 4.04), 0.32, stone)

        for y, z in [(-3.38, 0), (1.82, 3.08), (3.68, 3.16)]:
            post(x, y, z, y != 1.82)
        L.beam((x, 1.82, 4.1), (x, 3.68, 4.15), 0.29, stone)
        for j in range(3):
            L.cyl(x, 2.3 + j * 0.45, 3.16, 4.06, 0.107, stone)
angle = 0
rot = Matrix.Rotation(angle, 4, "Z")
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
s["reference"] = "DEC-D / " + key
s["sheet_sha256"] = "876947dd86c65f55124e006e0cd6ec24379032eccdb3912b05f87f735065f50d"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(path.with_suffix(".blend")), compress=True)
s.render.filepath = str(path)
L.render()
