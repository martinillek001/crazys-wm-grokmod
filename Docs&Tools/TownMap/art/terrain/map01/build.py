"""Terrain-only background for the town map. Run with bpy 4.5.17."""

import bpy, sys, random, math
from pathlib import Path
from math import sin, cos, pi, tau

here = Path(__file__).resolve().parent
sys.path.insert(
    0, str(here if (here / "lib.py").is_file() else here.parents[2] / "blender")
)
import lib as L
import town_map as T

T.check_layout()
random.seed(3307)
u = random.uniform
pick = random.choice


def mat(name, c, contrast=0.35, scale=0.65, kind="plaster"):
    m = L.mat_textured(
        name,
        kind,
        tuple(t * (1 - contrast) for t in c),
        tuple(t * (1 + contrast) for t in c),
        scale=scale,
        bump=0.15,
    )
    for node in m.node_tree.nodes:
        if node.type == "VALTORGB":
            node.color_ramp.elements[0].position = 0.29
            node.color_ramp.elements[1].position = 0.72
        if node.type == "TEX_NOISE":
            node.inputs["Detail"].default_value = 3
    return m


def palette(name, cols, *args):
    return [mat(name + str(i), c, *args) for i, c in enumerate(cols)]


groups = {}


def face(name, m, pts):
    v, f = groups.setdefault((name, m), ([], []))
    f.append(tuple(range(len(v), len(v) + len(pts))))
    v.extend(pts)


def flat(n, m, p, z):
    face(n, m, [(x, y, z) for x, y in p])


def rect(n, m, x, y, w, h, z):
    flat(n, m, [(x, y), (x + w, y), (x + w, y + h), (x, y + h)], z)


def disk(n, m, x, y, r, s, z, num=12):
    flat(
        n,
        m,
        [(x + r * cos(tau * j / num), y + s * sin(tau * j / num)) for j in range(num)],
        z,
    )


def tile(n, m, x, y, w, h, z, c, b, rough=0):
    pts = [
        (x + c, y),
        (x + w - c, y),
        (x + w, y + c),
        (x + w, y + h - c),
        (x + w - c, y + h),
        (x + c, y + h),
        (x, y + h - c),
        (x, y + c),
    ]
    outer = [(a + u(-rough, rough), d + u(-rough, rough), z - b) for a, d in pts]
    inner = [
        (a + (b if a < x + w / 2 else -b), d + (b if d < y + h / 2 else -b), z)
        for a, d, _ in outer
    ]
    face(n, m, inner)
    for j in range(8):
        face(n, m, [outer[j - 1], outer[j], inner[j], inner[j - 1]])


def square(n, m, x, y, r, z):
    flat(
        n, m, [(x + r * cos(j * pi / 2), y + r * sin(j * pi / 2)) for j in range(4)], z
    )


def stroke(name, m, x, y, X, Y, w, z):
    a = math.atan2(Y - y, X - x)
    dx = -sin(a) * w / 2
    dy = cos(a) * w / 2
    flat(
        name,
        m,
        [(x + dx, y + dy), (x - dx, y - dy), (X - dx, Y - dy), (X + dx, Y + dy)],
        z,
    )


def flush():
    for (name, m), (vs, fs) in groups.items():
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vs, [], fs)
        mesh.update()
        ob = bpy.data.objects.new(name, mesh)
        L.COL.objects.link(ob)
        mesh.materials.append(m)
    groups.clear()


def within(x, y, box, pad=0):
    a, b, c, d = box
    return a - pad <= x <= c + pad and b - pad <= y <= d + pad


# The market square and the two formal promenades.
def plaza(a, b, c, d, bands, centres):
    stone = palette(
        "Travertine",
        [
            (0.72, 0.59, 0.409),
            (0.62, 0.46, 0.30),
            (0.68, 0.53, 0.377),
            (0.65, 0.535, 0.41),
            (0.76, 0.64, 0.49),
        ],
        0.22,
        0.28,
    )
    dark = mat("Black basalt", (0.037, 0.042, 0.054))
    red = mat("Porphyry", (0.31, 0.084, 0.035))
    honey = mat("Ochre", (0.76, 0.38, 0.081))
    cream = mat("Ivory", (0.91, 0.78, 0.55))
    rect("Bed", dark, a, b, c - a, d - b, 0.017)
    nx = round((c - a) / 1.6)
    ny = round((d - b) / 1.6)
    w = (c - a) / nx
    h = (d - b) / ny
    for j in range(nx):
        for k in range(ny):
            x = a + j * w
            y = b + k * h
            tile(
                "Octagons",
                pick(stone),
                x + 0.018,
                y + 0.018,
                w - 0.036,
                h - 0.036,
                0.05,
                0.248,
                0.021,
            )
            for r, m, z in [
                (0.247, red, 0.002),
                (0.159, honey, 0.004),
                (0.091, dark, 0.006),
            ]:
                square("Opus sectile", m, x, y, r, z + 0.05)
    for x in [a, c]:
        rect("Border", red, x - 0.25, b - 0.24, 0.50, d - b + 0.48, 0.078)
        rect("Fillet", honey, x - 0.09, b - 0.24, 0.18, d - b + 0.48, 0.082)
    for y in [b, d]:
        rect("Border", red, a - 0.25, y - 0.25, c - a + 0.5, 0.50, 0.085)
        rect("Fillet", honey, a - 0.25, y - 0.09, c - a + 0.5, 0.18, 0.088)
    for x in bands:
        for w, m, z in [
            (1.74, dark, 0.01),
            (1.60, honey, 0.012),
            (1.43, red, 0.014),
            (1.22, cream, 0.016),
        ]:
            rect("Frieze", m, x - w / 2, b, w, d - b, z + 0.05)
        for j in range(math.floor((d - b) / 1.54)):
            p = [
                (x + (a - 2) * 0.22, b + j * 1.54 + v * 0.22)
                for a, v in [(4, 0), (0, 0), (0, 5), (2, 5), (2, 2), (4, 2), (4, 7)]
            ]
            for (aa, bb), (cc, dd) in zip(p, p[1:]):
                rect(
                    "Greek key",
                    dark,
                    min(aa, cc) - 0.105,
                    min(bb, dd) - 0.105,
                    abs(aa - cc) + 0.21,
                    abs(bb - dd) + 0.21,
                    0.07,
                )
            for k in range(7):
                rect(
                    "Tesserae",
                    stone[2],
                    x - 0.8,
                    b + j * 1.54 + k * 0.22,
                    0.8 * 2,
                    0.014,
                    0.075,
                )
    for x, y in centres:
        for i, (r, m) in enumerate(
            [(1.57, dark), (1.47, honey), (1.33, cream), (1.16, red), (1.065, dark)]
        ):
            disk("Roundel", m, x, y, r, r, 0.08 + i * 0.003, 48)
        for k in range(16):
            a = k * pi / 8

            def pt(d, b=0):
                return (x + d * cos(a) - b * sin(a), y + d * sin(a) + b * cos(a))

            for side, m in [(-1, honey), (1, cream)]:
                flat(
                    "Compass",
                    m,
                    [pt(0), pt(0.43, 0.15 * side), pt(0.98 if k % 2 == 0 else 0.63)],
                    0.10,
                )
        disk("Heart", red, x, y, 0.23, 0.23, 0.11)
        disk("Heart", honey, x, y, 0.13, 0.13, 0.115)


plaza(
    *T.SQUARE,
    [10, 20, 31, 41],
    [(x, y) for x in (15, 25.5, 36) for y in (-31, -19, -7, 5)],
)
flush()
# Pave the union of the streets once. Only exposed edges get kerbs.
streets = T.STREETS[:-1] + [
    (98.8, 24.5, 103, 29.5),
    (96, -96, 103, 30),
    (-4, -101.2, 4, -98.8),
]
blocks = palette(
    "Setts",
    [
        (0.27, 0.20, 0.185),
        (0.445, 0.34, 0.29),
        (0.34, 0.26, 0.23),
        (0.25, 0.213, 0.215),
        (0.36, 0.285, 0.255),
    ],
    0.31,
    0.45,
)
slate = palette(
    "Slate", [(0.11, 0.102, 0.127), (0.16, 0.143, 0.152), (0.209, 0.169, 0.16)], 0.32
)
bed = mat("Mortar", (0.055, 0.041, 0.045))
grid = set()
for a, b, c, d in streets:
    for i in range(round(2 * a), round(2 * c)):
        for j in range(round(2 * b), round(2 * d)):
            if not any(
                within(i / 2 + 0.25, j / 2 + 0.25, r)
                for r in [T.SQUARE, (46, 30, 50, 66), (-24, 72, -21, 108.8)]
            ):
                grid.add((i, j))
for i, j in sorted(grid):
    x = i / 2
    y = j / 2
    edge = any(
        (i + di, j + dj) not in grid for di, dj in [(1, 0), (-1, 0), (0, 1), (0, -1)]
    )
    rect("Mortar", bed, x, y, 0.5, 0.5, -0.002)
    if edge:
        tile("Kerb", blocks[1], x + 0.01, y + 0.01, 0.48, 0.48, 0.091, 0.045, 0.023)
    elif (i + j) % 37 == 0 and any(
        (i + di, j + dj) not in grid for di, dj in [(2, 0), (-2, 0), (0, 2), (0, -2)]
    ):
        for k in range(4):
            rect("Grate", slate[1], x + 0.03 + k * 0.12, y, 0.058, 0.475, 0.038)
    else:
        tile(
            "Setts",
            pick(
                slate
                if (i % 10 == 0 and abs(x) < 4 or j % 12 == 0 and abs(x) > 4)
                else blocks
            ),
            x + 0.014,
            y + 0.014,
            0.472,
            0.472,
            u(0.031, 0.058),
            0.065,
            0.038,
            0.012,
        )
    if len(groups.get(("Mortar", bed), ([], []))[1]) > 7500:
        flush()
flush()
# Formal upper quarter paving within the existing street widths.
plaza(46, 30, 50, 66, [], [(48, y) for y in (36, 48, 60)])
plaza(-24, 72, -21, 108.8, [], [])
flush()
# Continuous river. Deeper centre, reflected sky and rippled margins.
r0, r1 = T.RIVER
water = palette(
    "River",
    [(0.014, 0.102, 0.221), (0.012, 0.153, 0.245), (0.018, 0.213, 0.289)],
    0.59,
    0.099,
)
rect("River", water[0], r0, -340, 54, 680, -0.35)
foam = palette(
    "Ripples",
    [
        (0.065, 0.36, 0.48),
        (0.47, 0.78, 0.86),
        (0.028, 0.22, 0.33),
        (0.015, 0.083, 0.15),
    ],
)
for x, side in [(r0, 1), (r1, -1)]:
    for j in range(-340, 340):

        def depth(t):
            return 5 + 1.57 * sin(t * 0.27) + 0.56 * sin(t * 0.61)

        for k in range(2):
            flat(
                "Shallows",
                water[k + 1],
                [
                    (x, j),
                    (x + side * depth(j) / (1 + k * 2), j),
                    (x + side * depth(j + 1) / (1 + k * 2), j + 1),
                    (x, j + 1),
                ],
                -0.34 + k * 0.012,
            )
        a = x - 1 if side == 1 else x
        face(
            "Retaining wall",
            slate[1],
            [(x, j, -0.42), (x, j + 1, -0.42), (x, j + 1, 0.21), (x, j, 0.21)],
        )
        rect("Sill", slate[1], a, j, 1, 1, 0.195)
        tile("Coping", pick(blocks), a + 0.01, j + 0.01, 0.98, 0.98, 0.26, 0.049, 0.043)
        for y in [j, j + 0.5]:
            stroke(
                "Foam", foam[0], x, y, x + side * u(0.04, 0.31), y + 0.51, 0.13, -0.30
            )
for _ in range(79000):
    x = u(r0 + 0.6, r1 - 0.6)
    y = u(-260, 240)
    w = u(0.07, 0.59)
    if abs(x + y - 22) > 284 or abs(x - y - 42) > 304:
        continue
    flat(
        "Wavelets",
        pick(foam if sin(0.25 * x + 0.08 * y) > 0.24 else foam[2:]),
        [(x - w, y - w), (x + 0.078, y - 0.078), (x + w, y + w)],
        u(-0.314, -0.302),
    )
flush()
# Only the walking surfaces of bridge and docks.
rect("Span", bed, 102.4, 24.2, 57.2, 5.6, 0.81)
for i in range(65):
    for j in range(8):
        tile(
            "Bridge deck",
            pick(blocks if j not in (0, 7) else slate),
            102.4 + i * 0.88,
            24.2 + j * 0.7,
            0.855,
            0.675,
            0.9,
            0.049,
            0.033,
        )
wood = palette(
    "Oak",
    [
        (0.325, 0.135, 0.041),
        (0.44, 0.218, 0.088),
        (0.275, 0.097, 0.039),
        (0.38, 0.157, 0.045),
        (0.203, 0.079, 0.031),
    ],
    0.28,
    0.37,
)
iron = mat("Pitch", (0.037, 0.022, 0.017))


def deck(x, y, n, h, z):
    rect("Backing", iron, x, y, n * 0.5, h, z - 0.04)
    for j in range(n):
        a = x + j * 0.5
        tile("Boards", pick(wood[:4]), a, y, 0.473, h - 0.024, z, 0.032, 0.019, 0.008)
        for b in [y + 0.12, y + h - 0.14]:
            for dx in [0.098, 0.376]:
                disk("Nails", iron, a + dx, b, 0.052, 0.052, z + 0.004, 7)
        b = y + u(0.5, h - 0.5)
        for k in range(3):
            disk(
                "Knot",
                wood[4 - k],
                a + 0.24,
                b,
                0.091 - 0.027 * k,
                0.195 - 0.057 * k,
                z + 0.003 + k * 0.003,
            )
        for k in range(6):
            dx = u(0.04, 0.41)
            v = y + u(0.1, h - 1.22)
            stroke(
                "Fibres",
                pick(wood),
                a + dx,
                v,
                a + dx + 0.02,
                v + u(0.27, 1.15),
                0.026,
                z + 0.002,
            )


for y in [-78, -45, -12]:
    deck(103, y - 1.7, 38, 3.4, 0.60)
for y in range(-96, 20, 4):
    deck(96, y, 14, 4, 0.162)
deck(96, 20, 14, 2, 0.162)
flush()
# Farm access with curved wheel paths and graded shoulders.
fx, fy, ex, ey = T.lot_rect("farm")
mid = (fy + ey) / 2
soil = palette(
    "Loam",
    [
        (0.22, 0.086, 0.023),
        (0.37, 0.178, 0.068),
        (0.525, 0.275, 0.109),
        (0.435, 0.21, 0.076),
        (0.31, 0.14, 0.044),
    ],
    0.39,
    0.39,
)


def lane(a, b, c, d, half, z):
    prev = None
    n = round(math.hypot(c - a, d - b) * 4)
    dx = (c - a) * 4 / n
    dy = (d - b) * 4 / n
    for j in range(n + 1):
        x = a + dx * j / 4
        y = b + dy * j / 4
        shift = 0.33 * sin(0.031 * j) * min(1, j / 30, (n - j) / 30)

        def pos(q):
            return (x - dy * q, y + dx * q)

        row = [
            pos(shift + t + u(-r, r))
            for t, r in [
                (-half, 0.21),
                (-half + 0.5, 0.09),
                (-1.04, 0.045),
                (-0.78, 0.045),
                (0, 0.14),
                (0.78, 0.045),
                (1.04, 0.045),
                (half - 0.5, 0.09),
                (half, 0.21),
            ]
        ]
        if prev:
            for i, m in enumerate([4, 1, 0, 2, 2, 0, 1, 4]):
                flat("Lane", soil[m], [prev[i], prev[i + 1], row[i + 1], row[i]], z)
        prev = row
        for k in range(4):
            p = pick([-1, 1]) * u(half - 0.55, half)
            r = u(0.028, 0.139)
            disk(
                "Grit",
                pick(blocks + soil),
                *pos(shift + p),
                r,
                r * 0.75,
                z + u(0.002, 0.006),
                6,
            )


lane(0, -101.2, 0, -332, 3, 0.011)
lane(ex, mid, -1.7, mid, 2, 0.003)
lane(159, 27, 342, 27, 2.5, 0.011)
for side in [-1, 1]:
    for j in range(30):

        def arc(k):
            return (
                -4 + 3.09 * sin(k * pi / 60),
                mid + side * (0.91 + 3.09 * (1 - cos(k * pi / 60))),
            )

        stroke("Wheel turn", soil[0], *arc(j), *arc(j + 1), 0.18, 0.019)
flush()
rect(
    "Meadow",
    mat("Pasture", (0.117, 0.261, 0.021), 0.71, 0.074),
    -400,
    -400,
    503,
    800,
    -0.04,
)
grass = palette(
    "Blades",
    [
        (0.042, 0.118, 0.007),
        (0.11, 0.24, 0.016),
        (0.25, 0.414, 0.02),
        (0.48, 0.58, 0.048),
        (0.39, 0.46, 0.037),
    ],
)
rocks = palette(
    "Shale",
    [
        (0.086, 0.067, 0.058),
        (0.29, 0.25, 0.20),
        (0.41, 0.36, 0.30),
        (0.48, 0.395, 0.27),
    ],
)


def rock(x, y, r):
    a = u(0, tau)
    last = []
    for h, w in [(-0.09, 1), (0.35, 0.91), (0.82, 0.48)]:
        ring = []
        for j in range(7):
            t = j * tau / 7 + a
            d = r * w * u(0.77, 1.15)
            ring.append(
                (x + cos(t) * d + r * h * 0.22, y + sin(t) * d * 0.8, h * r - 0.022)
            )
        if last:
            for j in range(7):
                face(
                    "Outcrops",
                    pick(rocks[:2] if h < 0.5 else rocks[1:3]),
                    [last[j - 1], last[j], ring[j], ring[j - 1]],
                )
        last = ring
    face("Outcrops", rocks[3], last)


def tuft(x, y, h):
    for j in range(8):
        a = u(0, tau)
        dx, dy = cos(a) * h, sin(a) * h
        face(
            "Grass",
            pick(grass),
            [
                (x + dx * 0.17, y + dy * 0.17, -0.045),
                (x + dx * 0.17 - dy * 0.27, y + dy * 0.17 + dx * 0.27, -0.045),
                (x + dx * 0.73 + 0.04, y + dy * 0.73, h * u(0.36, 1.2)),
            ],
        )


leaf = palette(
    "Dock leaves",
    [
        (0.026, 0.117, 0.012),
        (0.073, 0.22, 0.021),
        (0.198, 0.359, 0.027),
        (0.41, 0.537, 0.048),
    ],
)
lupin = palette(
    "Lupin",
    [
        (0.275, 0.033, 0.36),
        (0.56, 0.126, 0.61),
        (0.96, 0.436, 0.74),
        (0.99, 0.78, 0.85),
    ],
)


def clump(x, y, h):
    for j in range(13):
        a = j * 2.39
        r = h * u(0.54, 1.08)
        dx = r * cos(a)
        dy = r * sin(a)
        base = (x, y, -0.04)
        pt = (x + dx, y + dy, u(0.24, 0.68) * h)
        mid = (x + dx * 0.47, y + dy * 0.47, pt[2] * 0.74 + 0.09)
        c = pick([0, 1, 1, 2])
        for sign in [-1, 1]:
            edge = (
                mid[0] + sign * 0.16 * dy,
                mid[1] - sign * 0.16 * dx,
                mid[2] - 0.087,
            )
            face("Foliage", leaf[c + (sign == 1)], [base, mid, edge])
            face("Foliage", leaf[c + (sign == 1)], [mid, pt, edge])


def bloom(x, y):
    h = u(0.66, 1.4)
    d = u(-0.235, 0.235)
    face("Stem", leaf[0], [(x - 0.051, y, -0.04), (x + 0.051, y, -0.04), (x + d, y, h)])
    for j in range(12):
        t = 0.45 + j * 0.05
        r = (1.42 - t) * 0.126
        disk(
            "Lupins",
            lupin[j // 3],
            x + d * t + r * cos(j * 2.4),
            y + r * sin(j * 2.4),
            r,
            r,
            t * h,
            7,
        )


rect("Meadow", L.MATS["Pasture"], 159, -400, 241, 800, -0.04)
flush()


# Linked variations of the approved F5 ground dressing, kept clear of lots.
def patch(k):
    for j in range(305):
        x = u(-3.48, 3.48)
        y = u(-3.48, 3.48)
        tuft(x, y, u(0.12, 0.43) * (0.74 + 0.33 * sin(x + y)))
    for j in range(12):
        clump(u(-3, 3), u(-3, 3), u(0.25, 0.68))
    if k % 4 == 0:
        for j in range(6):
            rock(u(-1, 1), u(-1, 1), u(0.25, 0.8))
    if k % 3 == 0:
        for j in range(14):
            a = u(-2.2, -0.55)
            b = u(-0.78, 0.85)
            clump(a, b, u(0.43, 0.75))
            bloom(a, b)
    for j in range(21):
        x = u(0.5, 2.1)
        y = u(-2, 0.15)
        disk(
            "Field flowers",
            pick(lupin[2:] + [blocks[1]]),
            x,
            y,
            0.11,
            0.11,
            u(0.19, 0.35),
            6,
        )
    mesh = bpy.data.meshes.new("F5 variant %02d" % k)
    vs = []
    fs = []
    ids = []
    for i, ((name, m), (v, f)) in enumerate(groups.items()):
        mesh.materials.append(m)
        offset = len(vs)
        vs.extend(v)
        fs.extend(tuple(t + offset for t in poly) for poly in f)
        ids.extend([i] * len(f))
    mesh.from_pydata(vs, [], fs)
    mesh.polygons.foreach_set("material_index", ids)
    mesh.update()
    groups.clear()
    return mesh


patches = [patch(k) for k in range(16)]
zones = (
    streets
    + [
        T.SQUARE,
        (-3, -335, 3, -101),
        (ex, mid - 2, -3, mid + 2),
        (159, 24.5, 340, 29.5),
    ]
    + [T.lot_rect(k) for k in T.LOTS]
)


# Smaller linked tufts soften the boundary without touching pavements.
def instance(m, x, y, size):
    ob = bpy.data.objects.new("F5", m)
    L.COL.objects.link(ob)
    ob.location = (x, y, 0)
    ob.rotation_euler.z = pick([0, pi / 2, pi, 3 * pi / 2])
    ob.scale = (size, size, u(0.65, 1.08) * size)


for x in range(-266, 337, 7):
    for y in range(-315, 302, 7):
        if 99 < x < 163 or abs(x + y - 22) > 293 or abs(x - y - 42) > 311:
            continue
        if any(within(x, y, r, 3.8) for r in zones):
            for dx in [-1.75, 1.75]:
                for dy in [-1.75, 1.75]:
                    if not any(within(x + dx, y + dy, r, 1.8) for r in zones):
                        instance(pick(patches), x + dx, y + dy, 0.5)
            continue
        ob = bpy.data.objects.new("F5", pick(patches))
        L.COL.objects.link(ob)
        ob.location = (x, y, 0)
        ob.rotation_euler.z = pick([0, pi / 2, pi, 3 * pi / 2])
        ob.scale.z = u(0.65, 1.16)
# Irregular edge dressing alongside paving and tracks
for r in streets + [T.SQUARE] + zones[len(streets) + 1 : len(streets) + 4]:
    a, b, c, d = r
    for i in range(int((c - a + d - b) * 16)):
        if i % 2:
            x = u(a, c)
            y = pick([b - u(0.2, 2.9), d + u(0.2, 2.9)])
        else:
            y = u(b, d)
            x = pick([a - u(0.2, 2.9), c + u(0.2, 2.9)])
        if 102.9 < x < 159 or any(within(x, y, t, 0.145) for t in zones):
            continue
        tuft(x, y, u(0.13, 0.41))
        if i % 15 == 0:
            clump(x, y, u(0.28, 0.61))
        if i % 63 == 0:
            bloom(x, y)
flush()
x0, y0, x1, y1 = T.WORLD
fit = [(x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 14), (x0, y1, 0)]
out = here / "map_bg.png"
L.setup_render(str(out), samples=8, mode="map", margin=0, fit_points=fit, px_per_m=20)
s = L.S
s.cycles.max_bounces = 1
s.cycles.use_denoising = True
s.cycles.tile_size = 1024
s.cycles.denoising_input_passes = "RGB_ALBEDO_NORMAL"
s.render.image_settings.color_mode = "RGB"
s.render.filepath = "//map_bg.png"
s["purpose"] = "Surface review only"
s["seed"] = 3307
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(here / "ground.blend"), compress=True)
# Render overlapping rows of the single camera frame to bound denoising memory.
s.render.use_border = True
s.render.use_crop_to_border = True
for i in range(5):
    low = max(0, i * 848 - 64)
    high = min(4240, (i + 1) * 848 + 64)
    s.render.border_min_y = (4240 - high + 0.01) / 4240
    s.render.border_max_y = min(1, (4240 - low + 0.01) / 4240)
    s.render.filepath = str(here / f"row{i}.png")
    L.render()
