"""DEC-A1 ornamental studies. Run with bpy 4.5.17 and panel A2 through A5."""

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
assert key in ("A2", "A3", "A4", "A5")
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


def pot(x, y, r):
    lathe(
        x,
        y,
        [
            (0.76 * r, 0),
            (0.82 * r, 0.09),
            (0.56 * r, 0.17),
            (0.84 * r, 0.4),
            (0.89 * r, 0.57),
        ],
        shade,
    )
    band(x, y, 0.49, r, 0.12, stone)
    band(x, y, 0.44, r * 0.91, 0.06, gold)
    bouquet((x, y, 0.54), r)


def baseblock(w, d, h):
    for z, k, t, m in [
        (0, 0.98, 0.15, shade),
        (0.15, 1, 0.12, stone),
        (0.27, 0.92, 0.13, shade),
        (0.4, 0.845, h - 0.72, stone),
        (h - 0.32, 0.91, 0.11, shade),
        (h - 0.21, 0.98, 0.065, gold),
        (h - 0.145, 1, 0.145, light),
    ]:
        cube(0, 0, z, w * k, d * k, t, m)
    for i in [-1, 1]:
        for j in [-1, 1]:
            cube(i * w * 0.39, j * d * 0.39, 0.39, 0.17, 0.17, h - 0.7, shade)
            cube(i * w * 0.39, j * d * 0.39, 0.42, 0.13, 0.22, h - 0.77, light)
    y = -d * 0.425
    cube(0, y, h * 0.5 + 0.03, w * 0.63, 0.055, h - 0.88, shade)
    cube(0, y - 0.029, h * 0.5 + 0.03, w * 0.6, 0.046, h - 0.98, stone)
    for i in [-1, 1]:
        for j in range(7):
            p = (
                i * (0.025 + j * 0.053) * w * 0.55,
                y - 0.075,
                h * 0.5 - 0.155 + j * j * 0.0085,
            )
            bar(p, (p[0] + i * 0.12, p[1], p[2] + 0.052), 0.037, gold)
            bar(p, (p[0] - i * 0.04, p[1], p[2] + 0.111), 0.032, gold)
        pot(i * (w / 2 + 0.39), -0.24, 0.54)


if key == "A2":
    for j in range(3):
        band(0, 0, j * 0.16, 3.35 - j * 0.21, 0.16, stone if j != 1 else shade)
    band(0, 0, 0.47, 2.77, 0.035, gold)
    band(0, 0, 0.5, 2.69, 0.035, stone)
    group = "Arcade"
    for j in range(8):
        a = j * pi / 4
        x, y, _ = polar(a, 2.58)
        for z, r, h, m in [
            (0.48, 0.415, 0.26, shade),
            (0.74, 0.37, 0.11, light),
            (0.85, 0.28, 0.1, gold),
            (0.95, 0.26, 0.1, stone),
            (3.45, 0.245, 0.09, gold),
            (3.53, 0.32, 0.16, stone),
            (3.68, 0.37, 0.11, shade),
        ]:
            band(x, y, z, r, h, m)
        lathe(x, y, [(0.207, 1), (0.215, 1.35), (0.173, 3.46)], stone)
        for i in range(12):
            line(
                [
                    polar(i * pi / 6, 0.205, 1.04) + V((x, y, 0)),
                    polar(i * pi / 6, 0.17, 3.45) + V((x, y, 0)),
                ],
                0.019,
                light,
            )
        p = polar(a, 2.58)
        q = polar(a + pi / 4, 2.58)
        for dz, r, m in [
            (0, 0.169, shade),
            (-0.088, 0.105, stone),
            (-0.166, 0.037, gold),
        ]:
            line(
                [
                    (p + q) * 0.5
                    + (q - p) * 0.5 * cos(t * pi / 24)
                    + V((0, 0, 3.686 + dz + 0.81 * sin(t * pi / 24)))
                    for t in range(25)
                ],
                r,
                m,
            )
    group = "Cupola"
    for z, r, h, m in [
        (4.34, 2.75, 0.14, shade),
        (4.48, 2.88, 0.18, stone),
        (4.66, 2.96, 0.1, gold),
    ]:
        band(0, 0, z, r, h, m)

    def dome(a, b):
        return polar(a, 2.82 * cos(b), 4.74 + 1.54 * sin(b))

    for i in range(16):
        a = i * pi / 8
        line(
            [dome(a, j * pi / 32) for j in range(17)],
            0.052,
            gold if i % 2 == 0 else shade,
        )
        for k in range(5):
            grid = [
                [dome(a + t * pi / 64, (k + j / 4) * pi / 10) for t in range(9)]
                for j in range(5)
            ]
            mesh(
                sum(grid, []),
                [(j, j + 1, j + 10, j + 9) for j in range(36) if j % 9 != 8],
                blue if (i + k) % 3 else slate,
            )
    for j in range(1, 5):
        line([dome(t * tau / 128, j * pi / 10) for t in range(129)], 0.026, slate)
    lathe(
        0,
        0,
        [(0.39, 6.21), (0.28, 6.35), (0.09, 6.42), (0.18, 6.54), (0.01, 6.89)],
        gold,
    )
    group = "Garlands"
    for j in range(8):
        a = j * pi / 4
        if j % 2 == 0:
            pot(*polar(a, 3.58)[:2], 0.59)
        for i in range(155):
            b = a + u(-0.35, 0.35)
            p = polar(b, u(2.64, 3.01), 4.7 + u(-0.32, 0.32))
            orb(p, 0.105, 0.052, 0.23, pick(leaf), polar(b + u(-1, 1), 1, u(-1, 1)), 8)
        for i in range(14):
            b = a + u(-0.32, 0.32)
            h = u(0.55, 1.46)
            p = polar(b, 2.98, 4.76)
            for k in range(20):
                t = k / 20
                r = 0.132 * (1 - 0.71 * t)
                orb(
                    p + polar(k * 2.4, r * 0.61, -t * h),
                    r,
                    r,
                    r * 1.39,
                    pick(lilac),
                    n=8,
                )
if key == "A4":
    baseblock(4.44, 2.22, 1.94)
    group = "Lion"
    orb((-0.46, 0.08, 2.62), 1.39, 0.69, 0.66)
    orb((-1.16, 0.06, 2.61), 0.71, 0.7, 0.71)
    orb((0.63, 0, 2.96), 0.78, 0.74, 1.035)
    for i in [-1, 1]:
        orb((-1.09, i * 0.475, 2.51), 0.77, 0.35, 0.53)
        bar((-1.34, i * 0.55, 2.18), (-0.38, i * 0.57, 2.091), 0.2)
        orb((-0.41, i * 0.57, 2.084), 0.38, 0.2, 0.151)
        bar((0.57, i * 0.43, 3.015), (0.84, i * 0.47, 2.254), 0.29)
        bar((0.76, i * 0.47, 2.221), (1.72, i * 0.49, 2.114), 0.225)
        orb((1.69, i * 0.49, 2.138), 0.32, 0.27, 0.198)
        for j in range(4):
            orb((1.88, i * 0.49 + j * 0.118 - 0.177, 2.079), 0.162, 0.08, 0.102, light)
    line(
        [
            (-1.43, 0.44, 2.85),
            (-1.8, 0.53, 2.62),
            (-1.97, 0.23, 2.26),
            (-2, -0.37, 2.09),
            (-1.85, -0.83, 2.08),
            (-1.35, -0.94, 2.089),
            (-0.98, -0.84, 2.17),
        ],
        0.081,
        stone,
    )
    bar((-1.12, -0.89, 2.128), (-0.74, -0.87, 2.25), 0.127)
    group = "Mane"
    orb((0.68, 0, 3.649), 0.86, 0.87, 1.104, shade)
    for layer in range(3):
        for j in range(26):
            a = tau * (j + layer * 0.39) / 26
            x = 0.64 + layer * 0.285

            def tuft(t):
                b = a + 0.16 * sin(t * 5 + a * 3)
                r = 0.69 + 0.16 * sin(t * pi) + 0.14 * t - 0.075 * layer
                return (
                    x - 0.71 * t,
                    r * cos(b),
                    3.774 + 1.09 * r * sin(b) - t * (0.86 + 0.25 * sin(7 * a)),
                )

            line(
                [tuft(t / 8) for t in range(9)],
                [0.085, 0.152, 0.181, 0.18, 0.165, 0.141, 0.098, 0.047, 0.005],
                pick([stone, light, stone]),
                12,
            )
    for j in range(17):
        a = 0.08 + pi * j / 16
        line(
            [
                (
                    1.43 - (1.42 + 0.13 * cos(5 * a)) * t,
                    (0.52 + 0.44 * sin(pi * t)) * cos(a) - 0.12 * t,
                    3.98
                    + (0.53 + 0.45 * sin(pi * t)) * sin(a)
                    - 0.46 * t * t
                    + 0.067 * sin(t * tau + 4 * a),
                )
                for t in [0, 0.16, 0.32, 0.5, 0.68, 0.85, 1]
            ],
            [0.053, 0.13, 0.17, 0.176, 0.155, 0.118, 0.008],
            light if j % 3 == 0 else stone,
        )
    for i in [-1, 1]:
        for j in range(6):
            x = 1.36 - j * 0.114
            line(
                [
                    (
                        x - 0.32 * t,
                        i * (0.48 + 0.38 * sin(pi * t)) - 0.132,
                        4.21 - j * 0.096 - t * 1.18,
                    )
                    for t in (0, 0.18, 0.33, 0.52, 0.71, 0.89, 1)
                ],
                [0.042, 0.155, 0.166, 0.178, 0.134, 0.09, 0.006],
                stone,
            )
    group = "Lion muzzle"
    c = V((1.216, -0.105, 3.969))
    f = V((0.81, -0.586, 0.0))
    side = V((0.586, 0.81, 0))

    def face(x, y, z):
        return c + f * x + side * y + V((0, 0, z))

    orb(c, 0.632, 0.64, 0.676)
    for i in [-1, 1]:
        orb(face(-0.12, i * 0.523, 0.4), 0.192, 0.165, 0.212)
        orb(face(0.011, i * 0.563, 0.42), 0.095, 0.079, 0.12, shade)
        orb(face(0.409, i * 0.335, -0.068), 0.231, 0.23, 0.287)
        orb(face(0.562, i * 0.243, 0.086), 0.071, 0.058, 0.056, trim)
        bar(face(0.596, i * 0.115, 0.149), face(0.474, i * 0.44, 0.214), 0.087, light)
        orb(face(0.731, i * 0.146, -0.215), 0.228, 0.207, 0.158, light)
    bar(face(0.46, 0, 0.172), face(0.81, 0, -0.106), 0.19)
    orb(face(0.905, 0, -0.108), 0.095, 0.161, 0.084, trim)
    orb(face(0.667, 0, -0.377), 0.239, 0.243, 0.124)


def portrait(x, y, z):
    orb((x, y, z), 0.31, 0.318, 0.408)
    loft(
        [
            (x, y - 0.128, z - 0.395, 0.092, 0.102),
            (x, y - 0.102, z - 0.273, 0.205, 0.211),
            (x, y - 0.062, z - 0.05, 0.286, 0.274),
            (x, y, z + 0.142, 0.303, 0.296),
        ]
    )
    bar((x, y - 0.319, z + 0.047), (x, y - 0.384, z - 0.126), 0.046)
    orb((x, y - 0.296, z - 0.218), 0.088, 0.032, 0.026, shade)
    for i in [-1, 1]:
        bar(
            (x + i * 0.047, y - 0.316, z + 0.046),
            (x + i * 0.212, y - 0.238, z + 0.064),
            0.033,
        )
        bar(
            (x + i * 0.073, y - 0.32, z - 0.008),
            (x + i * 0.174, y - 0.277, z - 0.016),
            0.022,
            trim,
        )
        orb((x + i * 0.294, y, z - 0.045), 0.042, 0.059, 0.093)
    orb((x, y + 0.096, z + 0.148), 0.358, 0.36, 0.326, shade)
    for i in range(19):
        a = -pi / 2 + tau * i / 19
        line(
            [
                V((x, y + 0.073, z))
                + polar(
                    a + 0.35 * (1 - t),
                    0.061 + 0.293 * sin(min(1, t * 1.6) * pi / 2),
                    0.475 - t * t * (0.675 + 0.401 * sin(a)),
                )
                for t in [0, 0.2, 0.4, 0.6, 0.8, 1]
            ],
            [0.031, 0.076, 0.081, 0.082, 0.068, 0.015],
            stone,
        )


if key == "A5":
    baseblock(2.19, 1.88, 2.04)
    group = "Mantle"
    for i in range(23):
        a = i * pi / 22
        line(
            [
                (cos(a) * r, sin(a) * 0.58 + y, z + 0.046 * cos(6 * a))
                for z, r, y in [
                    (5.24, 0.551, 0.04),
                    (4.93, 0.74, 0.095),
                    (4.16, 0.79, 0.2),
                    (3.36, 0.898, 0.178),
                    (2.65, 1.04, 0.245),
                ]
            ],
            [0.139, 0.125, 0.11, 0.13, 0.147],
            stone if i % 2 else shade,
        )
    group = "Knight"
    for i in [-1, 1]:
        x = 0.305 * i
        orb((x, -0.143, 2.149), 0.176, 0.321, 0.131)
        loft(
            [
                (x, 0, 2.18, 0.13, 0.139),
                (x, 0.028, 2.581, 0.183, 0.182),
                (x, 0, 2.888, 0.155, 0.145),
                (x, 0, 3.196, 0.197, 0.196),
                (x * 0.7, 0.02, 3.891, 0.243, 0.235),
            ]
        )
        orb((x, -0.111, 2.994), 0.171, 0.119, 0.201, light)
        band(x, 0, 2.799, 0.189, 0.06, gold)
    loft(
        [
            (0, 0, 3.336, 0.695, 0.448),
            (0, 0, 3.48, 0.66, 0.42),
            (0, 0, 4.105, 0.451, 0.329),
        ],
        stone,
        60,
        0.072,
    )
    loft(
        [
            (0, 0, 4.04, 0.464, 0.346),
            (0, 0, 4.36, 0.455, 0.35),
            (0, 0, 4.88, 0.694, 0.436),
            (0, 0, 5.133, 0.65, 0.357),
            (0, 0, 5.248, 0.248, 0.251),
            (0, 0, 5.464, 0.196, 0.206),
        ]
    )
    for z, w, d in [(3.357, 0.721, 0.47), (4.064, 0.492, 0.377), (4.139, 0.488, 0.376)]:
        loft([(0, 0, z, w, d), (0, 0, z + 0.049, w, d)], gold, 60)
    group = "Portrait"
    portrait(0, -0.043, 5.702)
    pivot = V((0, -0.043, 5.702))
    for (g, m, sm), (vs, fs) in parts.items():
        if g == "Portrait":
            vs[:] = [
                pivot + Matrix.Rotation(-0.32, 3, "X") @ (V(v) - pivot) for v in vs
            ]
    group = "Knight"
    for i in [-1, 1]:
        orb((i * 0.586, 0, 4.974), 0.281, 0.356, 0.291, light)
        orb((i * 0.463, -0.363, 5.067), 0.097, 0.058, 0.097, gold)
        bar((i * 0.654, -0.061, 4.962), (i * 0.69, -0.386, 4.532), 0.188)
        bar(
            (i * 0.69, -0.386, 4.532),
            (i * 0.121, -0.617, 4.505 + i * 0.098),
            0.157,
            light,
        )
        orb((i * 0.081, -0.624, 4.505 + i * 0.098), 0.155, 0.124, 0.105)
    line(
        [
            (-0.46, -0.384, 5.057),
            (-0.241, -0.441, 4.909),
            (0, -0.46, 4.873),
            (0.241, -0.441, 4.909),
            (0.46, -0.384, 5.057),
        ],
        0.027,
        gold,
    )
    orb((0, -0.465, 4.813), 0.108, 0.041, 0.108, gold)
    group = "Greatsword"
    loft(
        [
            (0, -0.61, 2.311, 0.008, 0.01),
            (0, -0.61, 2.701, 0.101, 0.061),
            (0, -0.61, 4.221, 0.133, 0.079),
        ],
        light,
        4,
    )
    line([(0, -0.671, 2.74), (0, -0.689, 4.212)], 0.019, gold)
    band(0, -0.61, 4.17, 0.071, 0.586, gold)
    line(
        [
            (-0.443, -0.61, 4.143),
            (-0.287, -0.61, 4.24),
            (0, -0.61, 4.249),
            (0.287, -0.61, 4.24),
            (0.443, -0.61, 4.143),
        ],
        0.061,
        gold,
    )
    orb((0, -0.61, 4.765), 0.094, 0.09, 0.092, gold)
if key == "A3":
    group = "Pool"
    for r, z, h, m in [
        (2.28, 0, 0.14, shade),
        (2.22, 0.14, 0.12, light),
        (2.11, 0.26, 0.54, shade),
        (2.17, 0.799, 0.064, gold),
        (2.24, 0.863, 0.138, stone),
        (1.975, 1.001, 0.03, water),
    ]:
        band(0.56, -0.49, z, r, h, m)
    for i in range(20):
        a = tau * i / 20
        orb(V((0.56, -0.49, 0.524)) + polar(a, 2.1), 0.124, 0.124, 0.198, stone)
        orb(V((0.56, -0.49, 0.514)) + polar(a, 2.2), 0.073, 0.073, 0.098, gold)
    cube(-0.89, 1.041, 0.02, 3.98, 2.23, 0.735, shade)
    cube(-0.89, 1.041, 0.746, 4.114, 2.32, 0.219, stone)
    for x, y in [(-2.914, 0.051), (1.464, 1.667), (-2.716, 1.852)]:
        pot(x, y, 0.596)
    group = "Spring"
    for i in range(19):
        a = i * 2.4
        r = u(0.32, 0.68)
        orb(
            (-1.026 + 0.836 * cos(a), 0.787 + 0.564 * sin(a), 1.221),
            r,
            r * 0.861,
            r * 0.819,
            shade if i % 3 == 0 else stone,
        )
    orb((-1.19, 0.88, 1.698), 0.938, 0.85, 0.66)
    group = "Drapery"
    loft(
        [
            (-0.61, 0.14, 1.555, 0.761, 0.561),
            (-0.488, 0.053, 1.751, 0.811, 0.64),
            (-0.341, -0.056, 2.195, 0.634, 0.53),
            (-0.361, -0.063, 2.641, 0.633, 0.528),
            (-0.72, 0.35, 2.795, 0.82, 0.795),
            (-1.01, 0.67, 2.894, 0.56, 0.47),
        ],
        stone,
        64,
        0.082,
    )
    for j in range(6):
        z = 1.647 + j * 0.157
        line(
            [
                (-1.23, 0.72, z + 0.552),
                (-1.131, -0.139, z + 0.16),
                (-0.829, -0.491, z),
                (-0.38, -0.617, z + 0.125),
                (-0.14, -0.592, z + 0.258),
            ],
            0.063,
            light,
        )
    orb((-0.23, -0.512, 1.563), 0.167, 0.381, 0.112)
    loft(
        [
            (-1.11, 0.707, 2.219, 0.59, 0.56),
            (-1.068, 0.703, 2.606, 0.595, 0.533),
            (-1.037, 0.662, 2.98, 0.401, 0.358),
            (-0.962, 0.561, 3.461, 0.524, 0.426),
            (-0.926, 0.545, 3.661, 0.591, 0.336),
            (-0.89, 0.492, 3.769, 0.214, 0.213),
            (-0.841, 0.475, 4.016, 0.174, 0.18),
        ],
        light,
        56,
        0.047,
    )
    for j in range(4):
        line(
            [
                (-1.426, 0.503, 3.761 - j * 0.054),
                (-1.235, 0.219, 3.485 - j * 0.074),
                (-0.879, 0.13, 3.23 - j * 0.067),
                (-0.592, 0.286, 3.171 - j * 0.061),
            ],
            0.049,
            stone,
        )
    group = "Water bearer"
    portrait(-0.817, 0.411, 4.142)
    pivot = V((-0.817, 0.411, 4.142))
    for (g, m, sm), (vs, fs) in parts.items():
        if g == "Water bearer":
            vs[:] = [
                pivot
                + Matrix.Rotation(0.89, 3, "Z")
                @ Matrix.Rotation(0.213, 3, "X")
                @ (V(v) - pivot)
                for v in vs
            ]
    for j in range(15):
        a = j * 0.216
        line(
            [
                (-0.85 + 0.313 * cos(a), 0.443 + 0.277 * sin(a), 4.377),
                (-0.951 + 0.354 * cos(a), 0.514 + 0.344 * sin(a), 4.104),
                (-1.368 + 0.278 * cos(a), 0.852 + 0.294 * sin(a), 3.794),
                (-1.523 + 0.24 * cos(a), 0.911 + 0.253 * sin(a), 3.262),
                (-1.702 + 0.19 * cos(a), 0.948 + 0.256 * sin(a), 2.921),
                (-1.551 + 0.087 * cos(a), 0.911, 2.641 + u(-0.189, 0.23)),
            ],
            [0.053, 0.091, 0.122, 0.113, 0.083, 0.01],
            stone,
        )
    for p, q, t in [
        ((-1.394, 0.53, 3.586), (-1.19, -0.138, 3.089), (-0.127, -0.348, 3.201)),
        ((-0.461, 0.51, 3.578), (-0.09, 0.45, 3.121), (0.49, 0.011, 3.022)),
    ]:
        bar(p, q, 0.17)
        bar(q, t, 0.135)
        orb(t, 0.179, 0.124, 0.107)
    group = "Amphora"
    line(
        [
            (-0.343, 0.021, 3.248),
            (-0.171, -0.043, 3.192),
            (0.079, -0.181, 3.076),
            (0.437, -0.32, 2.941),
            (0.636, -0.401, 2.844),
            (0.832, -0.467, 2.773),
            (0.916, -0.491, 2.734),
        ],
        [0.149, 0.312, 0.401, 0.327, 0.16, 0.154, 0.205],
        shade,
        32,
    )
    for x, y, z, r in [(0.614, -0.397, 2.859, 0.176), (0.888, -0.48, 2.75, 0.214)]:
        line([(x, y, z), (x + 0.059, y - 0.026, z - 0.03)], [r, r], gold, 32)
    line(
        [
            (0.138, -0.19, 3.342),
            (0.356, -0.236, 3.535),
            (0.601, -0.307, 3.376),
            (0.659, -0.406, 2.945),
        ],
        0.054,
        shade,
    )
    group = "Cascade"
    for j in range(7):
        a = tau * j / 7
        line(
            [
                V(
                    (
                        0.92 + 0.742 * t,
                        -0.49 - 0.477 * t,
                        2.72 - 0.398 * t - 1.29 * t * t,
                    )
                )
                + polar(a, 0.109 if j else 0)
                for t in (i / 20 for i in range(21))
            ],
            0.106 if j == 0 else 0.039,
            foam if j % 3 == 2 else water,
        )
    for r in [0.234, 0.398, 0.659, 0.906]:
        line(
            [
                V((1.603, -0.969, 1.036)) + polar(i * tau / 56, r, 0.009 * sin(i))
                for i in range(57)
            ],
            0.014,
            foam,
        )
    for j in range(43):
        orb(
            V((1.603, -0.969, 1.046)) + polar(j * 2.4, u(0.096, 0.363), u(0, 0.146)),
            0.036,
            0.039,
            0.068,
            foam,
            n=8,
        )
rot = Matrix.Rotation(0.47 if key != "A2" else pi / 8, 4, "Z")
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
s["reference"] = "DEC-A1 / " + key
s["sheet_sha256"] = "d5c5fef766e07d10049bd2db68ab2bafa2048add2fbf5078a7332385d4b61430"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(path.with_suffix(".blend")), compress=True)
s.render.filepath = str(path)
L.render()
