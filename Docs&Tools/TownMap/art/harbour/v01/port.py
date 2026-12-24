"""DEC-C harbour studies for Blender 4.5.17. Primitives and brass lantern from DEC-A2."""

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
assert key in ("C1", "C2", "C3", "C4", "C5")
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
    L.point_light(x, -0.29, z + 0.23, 17, (1, 0.46, 0.12), 0.37)


group = "Rigging"
tar = mat("Pitch", (0.042, 0.019, 0.016))
walnut = mat("Walnut", (0.203, 0.057, 0.024))
rope = mat("Hemp", (0.698, 0.412, 0.182))
steel = mat("Gunmetal", (0.085, 0.096, 0.134), 0.39, 0.51)
cloth = mat("Flax sail", (0.97, 0.803, 0.546), 0.91)
seam = mat("Reef bands", (0.709, 0.471, 0.268))
red = mat("Lacquer", (0.441, 0.014, 0.032))
navy = mat("Ultramarine", (0.019, 0.076, 0.157))
planks = [trim, walnut, wood, wood, oak]


def rod(a, b, r, m):
    line([a, b], r, m, 12)


def beam(a, b, w, m):
    a, b = V(a), V(b)
    q = (b - a).to_track_quat("Z", "Y")
    join(
        [
            [
                p + q @ V((i * w / 2, j * w / 2, 0))
                for i, j in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
            ]
            for p in (a, b)
        ],
        m,
        False,
    )


def ring(p, r, t, m, vertical=False):
    line(
        [
            V(p)
            + V(
                (
                    r * cos(i * tau / 48),
                    0 if vertical else r * sin(i * tau / 48),
                    r * sin(i * tau / 48) if vertical else 0,
                )
            )
            for i in range(49)
        ],
        t,
        m,
    )


def coil(x, y, z):
    for j in range(5):
        ring((x, y, z + 0.031 + j * 0.042), 0.279 + 0.016 * sin(j * 3), 0.038, rope)


def barrel(x, y, z, r):
    def dims(t):
        return (r * (0.856 + 0.144 * sin(t * pi)), z + t * r * 2.52)

    lathe(x, y, [dims(i / 12) for i in range(13)], wood, 16)
    for i in range(16):
        line(
            [polar(i * pi / 8, *dims(j / 8)) + V((x, y, 0)) for j in range(9)],
            0.012,
            walnut,
        )
    for t in [0.047, 0.252, 0.748, 0.953]:
        a, b = dims(t)
        band(x, y, b - 0.045, a + 0.025, 0.09, steel)
    ring((x, y, z + r * 2.52), r * 0.834, 0.025, oak)


def crate(x, y, z, w):
    cube(x, y, z, w, w, w, trim)
    for j in range(5):
        t = w * (j - 2) / 5
        cube(x + t, y - w * 0.5, z, w * 0.192, 0.041, w, pick(planks[2:]))
        cube(x + w * 0.5, y + t, z, 0.041, w * 0.192, w, pick(planks[2:]))
        cube(x + t, y, z + w, w * 0.19, w, 0.032, wood)
    for s in [-1, 1]:
        for t in [-1, 1]:
            cube(x + s * w * 0.46, y + t * w * 0.46, z, 0.146, 0.146, w, walnut)
        for h in [z, z + w - 0.106]:
            cube(x, y + s * w * 0.495, h, w, 0.125, 0.11, oak)
            cube(x + s * w * 0.495, y, h, 0.122, w, 0.11, oak)
    beam(
        (x - w * 0.4, y - w * 0.545, z + 0.086),
        (x + w * 0.4, y - w * 0.545, z + w - 0.086),
        0.097,
        walnut,
    )
    beam(
        (x + w * 0.545, y + w * 0.4, z + 0.086),
        (x + w * 0.545, y - w * 0.4, z + w - 0.086),
        0.097,
        walnut,
    )


def sack(x, y, z, r):
    loft(
        [
            (x + r * 0.23 * t * t, y, z + t * 2.51 * r, r * w, r * w * 0.84)
            for t, w in [
                (0, 0.75),
                (0.17, 0.976),
                (0.4, 1),
                (0.67, 0.74),
                (0.86, 0.206),
                (0.97, 0.42),
                (1, 0.34),
            ]
        ],
        rope,
        32,
        0.069,
    )
    ring((x + r * 0.16, y, z + r * 2.16), r * 0.211, 0.03, walnut)


def net(x, y, z, w, h, depth):
    for side in (-1, 1):
        for j in range(-10, 22):
            ps = []
            for i in range(41):
                t = i / 40
                a = j * 0.113 + side * t * 0.73
                if 0 <= a <= 1:
                    ps.append(
                        (
                            x + w * (a - 0.5),
                            y - depth * sin(t * pi * 0.56) - 0.047 * sin(a * 22),
                            z - h * t - 0.121 * sin(a * pi),
                        )
                    )
            if len(ps) > 1:
                line(ps, 0.016, rope, 6)
    for i in range(6):
        orb(
            (x + w * (i * 0.2 - 0.5), y, z - 0.11 * sin(i * pi / 5)),
            0.067,
            0.073,
            0.064,
            oak,
            n=10,
        )


if key == "C1":
    group = "Quay decking"
    for y in [-1.46, 0, 1.46]:
        cube(0, y, 0.27, 19, 0.187, 0.198, walnut)
    for i in range(52):
        x = -9.5 + (i + 0.5) * 19 / 52
        cube(x, 0, 0.444, 0.358, 3.4, 0.156, pick([oak, wood, wood, trim]))
        for s in [-1, 1]:
            band(x, s * 1.35, 0.599, 0.027, 0.014, steel)
            for j in range(2):
                y = u(-1.6, 1)
                rod(
                    (x + s * 0.083, y, 0.601),
                    (x + s * 0.096, y + u(0.22, 0.58), 0.601),
                    0.007,
                    trim,
                )
    for i in range(6):
        x = -6.5 + i * 3
        for s in [-1, 1]:
            y = s * 1.604
            lathe(x, y, [(0.19, 0.006), (0.172, 1.183)], walnut, 12)
            band(x, y, 1.18, 0.167, 0.023, oak)
            for z in [0.21, 0.89, 1.073]:
                band(x, y, z, 0.191, 0.067, iron)
            ring((x, y + s * 0.184, 0.626), 0.124, 0.029, brass, True)
            if i in (0, 3, 4):
                line(
                    [
                        (x + j * 0.15, y, 1.02 - 0.353 * sin(j * pi / 20))
                        for j in range(21)
                    ],
                    0.044,
                    rope,
                )
    group = "Beacon"
    cube(-5, 1.285, 0.6, 0.22, 0.22, 3.849, walnut)
    beam((-5, 1.285, 4.21), (-5, 0, 4.21), 0.151, wood)
    beam((-5, 1.285, 3.334), (-5, 0.513, 4.206), 0.135, oak)
    rod((-5, 0, 4.229), (-5, 0, 3.868), 0.041, iron)
    lantern(-5, 2.914)
    for i in range(4):
        ring((-5, 1.285, 1.04 + i * 0.075), 0.165, 0.046, rope)
    coil(6.6, -0.973, 0.601)
if key == "C2":
    group = "Crane pedestal"
    for i in range(3):
        for j in range(3):
            for t in [-1, 1]:
                cube(
                    0.63 + (j - 1) * 0.774,
                    t * 0.523,
                    i * 0.39,
                    0.764,
                    1.036,
                    0.385,
                    pick([shade, stone, shade]),
                )
    cube(0.63, 0, 1.16, 2.408, 2.147, 0.165, stone)
    band(0.61, 0, 1.32, 0.914, 0.245, iron)
    group = "Windlass"
    for t in [-1, 1]:
        y = t * 0.337
        cube(0.596, y, 1.55, 0.305, 0.237, 3.177, wood)
        beam((0.57, y, 2.771), (-1.169, y, 4.886), 0.225, oak)
        beam((1.969, y, 1.353), (0.57, y, 4.14), 0.256, walnut)
        beam((-2.722, y, 5.477), (1.485, y, 4.099), 0.256, wood)
        for z in [1.745, 2.033, 4.347]:
            cube(0.596, y, z, 0.354, 0.301, 0.127, steel)
    for x, z, r in [
        (-2.554, 5.403, 0.225),
        (0.61, 4.428, 0.174),
        (1.174, 3.087, 0.188),
    ]:
        rod((x, -0.572, z), (x, 0.572, z), r, iron)
        rod((x, -0.616, z), (x, -0.572, z), r * 0.68, gold)
    p = V((1.174, -0.661, 3.087))
    ring(p, 0.887, 0.125, walnut, True)
    ring(p + V((0, -0.091, 0)), 0.895, 0.057, oak, True)
    for j in range(24):
        v = V((cos(j * pi / 12), 0, sin(j * pi / 12)))
        if j % 3 == 0:
            beam(p, p + v * 0.853, 0.101, oak)
        beam(p + v * 0.947, p + v * 1.074, 0.12, brass)
    rod(p + V((0, -0.204, 0)), p + V((0, 0.241, 0)), 0.213, brass)
    group = "Sling"
    line(
        [
            (-2.556, 0, 3.168),
            (-2.556, 0, 5.568),
            (-2.46, 0, 5.642),
            (1.077, 0, 4.434),
            (1.244, 0, 3.066),
        ],
        0.05,
        rope,
    )
    ring((-2.556, 0, 3.041), 0.144, 0.046, iron, True)
    sack(-2.551, 0, 1.268, 0.53)
    for j in range(9):
        line(
            [
                V((-2.557, 0, 0)) + polar(j * tau / 9, r, z)
                for r, z in [
                    (0.012, 2.965),
                    (0.556, 1.99),
                    (0.567, 1.56),
                    (0.408, 1.254),
                    (0.02, 1.22),
                ]
            ],
            0.031,
            walnut,
        )
    for z in [1.55, 1.814, 2.009]:
        ring((-2.557, 0, z), 0.554, 0.027, rope)
    barrel(1.953, -1.335, 0, 0.435)
    barrel(0.961, -1.494, 0, 0.345)
    coil(-1.047, -0.599, 0)
if key == "C5":
    group = "Cargo"
    crate(0.674, -0.124, 0, 1.313)
    crate(-0.613, 0.172, 0, 1.135)
    crate(0.881, -0.095, 1.353, 0.821)
    barrel(-1.492, -0.286, 0, 0.539)
    barrel(-0.494, 0.154, 1.179, 0.481)
    sack(1.66, -0.91, 0, 0.453)
    sack(1.812, 0.274, 0, 0.367)
    coil(0.041, -1.037, 0)
    net(0.714, -0.749, 1.426, 0.961, 1.293, 0.331)
    group = "Admiralty anchor"
    p = V((-1.385, -1.062, 0.288))
    q = V((-0.592, -1.018, 1.694))
    rod(p, q, 0.076, steel)
    ring(q, 0.158, 0.046, steel, True)
    beam((-0.976, -1.028, 1.644), (-0.406, -1.028, 1.328), 0.091, iron)
    line(
        [
            (-1.777, -1.063, 0.952),
            (-1.722, -1.06, 0.511),
            p,
            (-1.03, -1.064, 0.19),
            (-0.674, -1.064, 0.281),
        ],
        0.069,
        steel,
    )
    for x, z, dx, dz in [(-1.777, 0.952, 0.014, 0.212), (-0.674, 0.281, 0.179, 0.104)]:
        line(
            [(x - dx, -1.064, z - dz), (x, -1.064, z), (x + dx, -1.064, z + dz)],
            [0.034, 0.137, 0.004],
            steel,
        )
if key in ("C3", "C4"):
    large = key == "C3"
    group = "Carvel hull"
    length = 6.57 if large else 3.47
    width = 1.863 if large else 1.029
    height = 1.579 if large else 0.631

    def section(t, s, z):
        w = width * (0.03 + 0.965 * max(0, 1 - t * t) ** 0.635) * (1 - 0.13 * t)
        lift = t**4 * (0.871 if t > 0 else 0.645)
        return V(
            (
                length * t * (0.907 + 0.093 * z),
                s * w * (0.56 + 0.548 * sin(z * 1.95)),
                height * (z + lift * z * 0.674),
            )
        )

    def run(s, z):
        return [section(j / 24, s, z) for j in range(-24, 25)]

    def surface(rows, m):
        n = len(rows[0])
        mesh(
            sum(rows, []),
            [
                (j, j + 1, j + 1 + n, j + n)
                for j in range(n * (len(rows) - 1))
                if j % n < n - 1
            ],
            m,
        )

    for s in [-1, 1]:
        for j in range(10):
            lo = j / 10
            hi = (j + 1) / 10
            surface(
                [run(s, lo), run(s, hi)],
                (
                    [tar, walnut, trim, wood, walnut, trim, wood, wood, navy, walnut]
                    if large
                    else [tar, trim, wood, trim, walnut, wood, oak, wood, trim, oak]
                )[j],
            )
            line(run(s, lo), 0.018 if large else 0.012, iron, 6)
        surface(
            [run(s, 1), [section(k / 24, s * 0.934, 1) for k in range(-24, 25)]], oak
        )
        surface(
            [
                [section(k / 24, s * 0.934, z) for k in range(-24, 25)]
                for z in [0.54, 0.7, 0.86, 1]
            ],
            walnut,
        )
        for z, r, m in [
            (0.37, 0.061, iron),
            (0.748, 0.075, oak),
            (0.823, 0.032, gold),
            (1, 0.094, oak),
        ]:
            line(run(s, z), r * (1 if large else 0.6), m)
        if large:
            for j in range(-9, 10):
                t = j / 11
                p = section(t, s, 0.901)
                orb(p, 0.062, 0.062, 0.062, gold, n=10)
                if j % 2 == 0:
                    p = section(t, s, 0.574)
                    rod(p, p + V((0, s * 0.088, 0)), 0.115, brass)
                    rod(p + V((0, s * 0.089, 0)), p + V((0, s * 0.101, 0)), 0.079, tar)
            for j in range(-11, 12):
                p = section(j / 12, s, 1)
                rod(p, p + V((0, 0, 0.37)), 0.042, walnut)
            line([p + V((0, 0, 0.37)) for p in run(s, 1)], 0.057, brass)
    for i in [-1, 1]:
        line(
            [section(i, 0, z) for z in [0, 0.5, 1, 1.14]],
            0.123 if large else 0.076,
            walnut,
        )
    for j in range(14):
        surface(
            [
                [section(t / 24, s, 0.71 if large else 0.361) for t in range(-24, 25)]
                for s in [-1 + j / 7, -1 + (j + 0.985) / 7]
            ],
            pick([wood, oak, trim]),
        )
    for j in [-0.657, -0.302, 0.223, 0.585]:
        if not large:
            cube(j * length, 0, 0.522, 0.302, section(j, 1, 0.837).y * 1.89, 0.083, oak)
    if large:
        group = "Quarterdeck"
        cube(-3.951, 0, 1.282, 2.185, 2.044, 1.243, walnut)
        for s in [-1, 1]:
            for i in range(4):
                x = -4.726 + i * 0.51
                cube(x, s * 1.031, 1.826, 0.39, 0.083, 0.466, brass)
                cube(x, s * 1.079, 1.882, 0.277, 0.033, 0.356, glass)
                cube(x, s * 1.105, 1.882, 0.037, 0.021, 0.356, iron)
            for i in range(5):
                cube(-5.011 + i * 0.53, s * 1.162, 2.622, 0.077, 0.077, 0.361, oak)
            cube(-3.937, s * 1.162, 2.952, 2.31, 0.071, 0.074, brass)
        cube(-3.929, 0, 2.508, 2.501, 2.416, 0.164, oak)
        beam((4.401, 0, 1.7), (7.463, 0, 3.588), 0.145, wood)
        rod((7.463, 0, 3.588), (2.256, 0, 7.931), 0.031, rope)
        for x in [-2.336, 3.477]:
            barrel(x, -0.521, 1.141, 0.326)
        group = "Canvas and stays"
        for x, top, w, lower in [
            (-3.989, 6.897, 2.691, 3.394),
            (-0.924, 9.418, 4.166, 3.022),
            (2.439, 8.176, 3.837, 2.838),
        ]:
            line([(x, 0, 1.15), (x, 0, top)], [0.124, 0.068], walnut)
            for s in [-1, 1]:
                for j in [-1, 1]:
                    rod(
                        section((x + j * 0.873) / length, s, 1),
                        (x, 0, top - 0.69),
                        0.022,
                        rope,
                    )
            orb((x, 0, top), 0.098, 0.098, 0.134, gold)
            for z in [top - 0.931, top - 0.816]:
                band(x, 0, z, 0.195, 0.079, brass)
            tiers = (
                [(lower, top - 0.768, w)]
                if x < -3
                else [(lower, top - 2.317, w), (top - 2.156, top - 0.617, w * 0.708)]
            )
            for bottom, high, span in tiers:

                def sail(a, t):
                    b = sin(pi * t)
                    return V(
                        (
                            x + span * 0.454 * a + 0.527 * b + 0.122 * (1 - t),
                            -0.134
                            + span * 0.19 * a
                            - 0.543 * b * (1 - 0.41 * a * a)
                            - 0.035 * cos(7 * pi * a),
                            bottom
                            + t * (high - bottom)
                            + 0.244 * (1 - t) * (1 - a * a),
                        )
                    )

                surface(
                    [[sail(i / 24, j / 16) for i in range(-24, 25)] for j in range(17)],
                    cloth,
                )
                for i in range(-4, 5):
                    line(
                        [sail(i / 4, j / 16) + V((0, -0.039, 0)) for j in range(17)],
                        0.015 if abs(i) != 4 else 0.035,
                        seam,
                        6,
                    )
                line([sail(i / 24, 0) for i in range(-24, 25)], 0.042, seam)
                rod(sail(-1.108, 1), sail(1.108, 1), 0.072, walnut)
                for s in [-1, 1]:
                    rod(sail(s, 0), sail(s, 1), 0.02, rope)
                    rod(sail(s, 1), (x, 0, high + 0.495), 0.022, rope)
        surface(
            [
                [
                    (
                        -0.951 - i * 0.201,
                        0.035 * sin(i),
                        9.304 - 0.393 * j + 0.081 * sin(i),
                    )
                    for i in range(8)
                ]
                for j in [0, 1]
            ],
            red,
        )
    else:
        group = "Fishing gear"
        rod((0.483, 0, 0.208), (0.483, 0, 3.875), 0.075, wood)
        rod((-0.421, 0, 3.37), (1.428, 0, 3.37), 0.061, walnut)
        for s in [-1, 1]:
            rod((0.483, 0, 3.416), section(s * 0.977, 0, 1), 0.023, rope)
            rod((0.483, 0, 3.416), section(-0.46, s, 1), 0.017, rope)
        barrel(-1.606, 0.167, 0.259, 0.304)
        coil(1.648, -0.276, 0.612)
        net(-0.41, -1.035, 0.799, 1.267, 0.648, 0.226)
        for j in range(2):
            beam(
                (-2.299, 0.328 + j * 0.237, 0.794),
                (1.241, 0.354 + j * 0.237, 0.749),
                0.071,
                wood,
            )
            orb((1.274, 0.347 + j * 0.237, 0.748), 0.381, 0.099, 0.039, oak)
angle = {"C1": 0, "C2": 0.43, "C3": 0, "C4": 0.05, "C5": 0.39}[key]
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
s["reference"] = "DEC-C / " + key
s["sheet_sha256"] = "e1faeec2a140351e814c0e559d558511e1563bde1e2c9fd88c88c2f383671a4b"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(path.with_suffix(".blend")), compress=True)
s.render.filepath = str(path)
L.render()
