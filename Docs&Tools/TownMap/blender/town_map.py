"""Town map background (everything except the interactive buildings) + layout data for the engine.

    python town_map.py <out_dir> <samples> [px_per_m] [--decor]

Writes <out_dir>/map_bg.png, <out_dir>/map_bg.json (camera) and <out_dir>/map_layout.json (lots, districts, decor).
With --decor, houses and trees that would hide a lot become decor sprites (buildings.py house_a ... tree_d) listed in
map_layout.json, instead of being left out.
Interactive buildings are separate sprites (full/, lod50/, lod25/) drawn on top, sorted by "sort_y".
Lots stay empty ground here so a brothel slot that is not bought yet simply shows grass.
"""
import sys, os, math, random, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buildings as B
from lib import *  # noqa
import mathutils
from mathutils import Vector

# ------------------------------------------------------------------ layout (world metres; front of every lot faces -y)
# Stage 6a: the town of five districts, about three times the area of the old one, with houses only inside the walls.
# Every rival brothel stands in its own district (Rose Street is the player's own street), the temple stands on the
# market square, the workshop and the school have lots of their own, the player's house is next to the Golden Rose, and the
# Harbour lies between the town and the river. Stage 6b: the town sells no brothels (since stage 2a), so the two further
# brothel lots of Rose Street are gone (Martin's decision of 22 December); the player wins more brothels from the rivals.
LOTS = {
    # Rose Street: the Golden Rose, the player's house beside it and the clinic, among the houses of the pleasure quarter
    "golden_rose": (-80.0, 79.8),
    "clinic": (-75.0, 39.0),
    "player_house": (-60.0, 81.5),
    # Upper Town: the town hall, the theatre, the school and the Noble Salon of a rival
    "town_hall": (22.0, 38.5),
    "studio": (70.0, 39.5),
    "brothel_5": (20.0, 79.8),
    "school": (60.0, 80.0),
    # Market: the temple and the bank on the square, the casino, the shop and the Townhouse of a rival
    "temple": (33.0, 3.0),
    "bank": (16.0, 3.0),
    "centre": (-85.0, -28.0),
    "shop": (-64.0, -28.0),
    "brothel_4": (-34.0, -28.2),
    # Lower Town: the city gate, the prison, the arena, the workshop and the dive of a rival
    "city_gate": (0.0, -100.0),
    "prison": (-80.0, -63.0),
    "workshop": (-62.0, -66.0),
    "brothel_2": (-36.0, -66.2),
    "arena": (18.0, -62.0),
    # Harbour: the slave market and the Harbour Dive of a rival, on the quay
    "slave_market": (84.0, -64.5),
    "brothel_3": (82.0, -28.2),
    # outside the walls
    "farm": (-55.0, -128.0),
}
PLOTS = {  # plot rectangles relative to each building's origin (from buildings.py)
    "golden_rose": (-3.2, -7.8, 8.6, 2.8), "brothel_2": (-3.2, -7.8, 8.6, 2.8), "brothel_3": (-3.2, -7.8, 8.6, 2.8),
    "brothel_4": (-3.2, -7.8, 7.6, 2.8), "brothel_5": (-3.2, -7.8, 9.6, 2.8),
    "town_hall": (-8.5, -8.5, 8.5, 4.5), "bank": (-7.0, -9.0, 7.0, 6.0),
    "prison": (-9.0, -11.0, 9.5, 8.0), "city_gate": (-9.0, -6.5, 9.0, 4.5), "arena": (-12.8, -12.0, 12.8, 10.0),
    "clinic": (-9.0, -9.0, 9.5, 7.5), "studio": (-9.5, -9.5, 9.0, 7.5), "centre": (-9.5, -8.0, 9.5, 8.5),
    "farm": (-12.0, -10.0, 12.0, 9.0), "player_house": (-8.0, -9.5, 9.5, 5.0), "shop": (-9.0, -8.0, 7.5, 6.5),
    "slave_market": (-9.5, -9.5, 9.5, 8.5), "temple": (-7.0, -9.0, 7.0, 7.0), "workshop": (-7.0, -8.0, 7.0, 6.0),
    "school": (-8.0, -8.0, 8.0, 6.0),
}
KIND = {"golden_rose": "brothel", "town_hall": "service", "bank": "service", "prison": "service", "city_gate": "service",
        "shop": "service", "slave_market": "service", "temple": "service", "arena": "ownable", "clinic": "ownable",
        "studio": "ownable", "centre": "ownable", "farm": "ownable", "workshop": "ownable", "school": "ownable",
        "player_house": "home"}
for i in range(2, 8):
    KIND[f"brothel_{i}"] = "brothel"
WORLD = (-115.0, -145.0, 180.0, 125.0)  # map area the camera frames
WALL_S, WALL_N, WALL_W, WALL_E = -100.0, 110.0, -100.0, 100.0
RIVER = (104.0, 158.0)  # a broad river, as a harbour town would stand on
HARBOUR_X = 44.0        # the Harbour lies east of this line (from the temple and the arena), south of the bridge street
QUAY = (96.0, 103.0)    # the quay street along the river, where the east wall is open
QUAY_Y = (-96.0, 22.0)  # the open stretch of the east wall
BRIDGE_Y = (24.0, 30.0)  # the bridge street, through a gate of the east wall
# the districts as areas (x0, y0, x1, y1) and the street point where each name stands; keys as in the saves
DISTRICTS = {
    "rose": ((WALL_W, 24.0, 0.0, WALL_N), (-20.0, 69.0)),
    "upper": ((0.0, 24.0, WALL_E, WALL_N), (40.0, 69.0)),
    "market": ((WALL_W, -42.0, HARBOUR_X, 24.0), (-15.0, -39.0)),
    "lower": ((WALL_W, WALL_S, HARBOUR_X, -42.0), (-50.0, -77.0)),   # west of the gate, whose tower hid the name
    "harbour": ((HARBOUR_X, WALL_S, QUAY[1], 24.0), (99.5, -48.0)),
}
# what the houses of each district look like: house sprites with their weights, the share of trees, how dense
DISTRICT_LOOK = {
    "rose": ({"house_rose": 4, "house_c": 3, "house_a": 1, "house_b": 1}, .12, .85),
    "upper": ({"villa": 5, "house_b": 2, "house_d": 1}, .40, .40),
    "market": ({"house_a": 2, "house_b": 2, "house_d": 2, "house_e": 1}, .10, .90),
    "lower": ({"shack": 5, "house_e": 3, "house_a": 2}, .06, .95),
    "harbour": ({"warehouse": 5, "shack": 2, "house_e": 1}, .04, .90),
}
# streets inside the walls (x0, y0, x1, y1); the square is paved apart
STREETS = [(WALL_W + 1.2, y0, WALL_E - 1.2, y1) for (y0, y1) in ((-80, -74), (-42, -36), BRIDGE_Y, (66, 72))]
STREETS += [
    (-4, WALL_S + 1.2, 4, 72),                  # main road from the gate
    (WALL_W + 1.2, -2, -4, 2),                  # Market lane west of the main road
    (-52, -74, -48, 66),                        # western street, through Lower Town, the Market and Rose Street
    (40, -74, 44, -42),                         # the street between Lower Town and the Harbour
    (66, WALL_S + 1.2, 70, 24),                 # Harbour street, behind the quay
    (46, 30, 50, 66),                           # Upper Town street
    (-24, 72, -21, WALL_N - 1.2),               # Rose Street lane to the north wall
    (QUAY[0], QUAY_Y[0], QUAY[1], 30),          # the quay
]
SQUARE = (8, -36, 43, 14)
ON_SQUARE = ("temple", "bank")  # they stand on the north side of the square and face it
# the decor layer (town_map.py --decor): houses and trees that would hide a lot are kept as sprites of their own,
# drawn in depth order with the buildings, instead of being left out. Needs the game to draw the Decor of town_map.xml.
DECOR_LAYER = "--decor" in sys.argv
DECOR = []   # (sprite name, x, y, footprint rect, scale)

COBBLE_ST = mat_textured("cobble_street", "cobble", (0.34, 0.3, 0.26), (0.21, 0.18, 0.15), bump=.8)
PLAZA = mat_textured("plaza", "stone", (0.5, 0.46, 0.4), (0.36, 0.33, 0.29), scale=1.5, bump=.5)
DIRT_RD = mat_textured("dirt_road", "plaster", (0.3, 0.23, 0.15), (0.2, 0.15, 0.1), scale=.6, bump=.4)
WATER = mat_basic("river", (0.02, 0.06, 0.09), rough=.06)
FIELD_A = mat_textured("field_a", "wood", (0.45, 0.36, 0.14), (0.32, 0.25, 0.1), scale=1.5, bump=.3)
FIELD_B = mat_textured("field_b", "grass", (0.2, 0.3, 0.08), (0.1, 0.17, 0.05), scale=.4, bump=.3)
MEADOW = mat_textured("meadow", "grass", (0.2, 0.28, 0.09), (0.09, 0.15, 0.05), scale=.18, bump=.2)


def lot_rect(name):
    X, Y = LOTS[name]
    a, b, c, d = PLOTS[name]
    return (X + a, Y + b, X + c, Y + d)


def boxes_mesh(boxes, m, name="boxes"):
    """Many axis-aligned boxes as one mesh object (fast for walls, merlons, crop rows)."""
    verts, faces = [], []
    for (x0, y0, z0, x1, y1, z1) in boxes:
        i = len(verts)
        verts += [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        faces += [(i, i + 3, i + 2, i + 1), (i + 4, i + 5, i + 6, i + 7), (i, i + 1, i + 5, i + 4),
                  (i + 1, i + 2, i + 6, i + 5), (i + 2, i + 3, i + 7, i + 6), (i + 3, i, i + 4, i + 7)]
    return poly(verts, faces, m, name=name)


def make_proto(builder, name):
    """Run builder at the origin, bake everything into one hidden mesh to instance cheaply."""
    before = set(bpy.data.objects.keys())
    builder()
    new = [o for o in bpy.data.objects if o.name not in before]
    meshes = [o for o in new if o.type == "MESH"]
    for o in new:
        if o.type != "MESH":
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    bpy.ops.object.convert(target="MESH")
    bpy.ops.object.join()
    p = bpy.context.view_layer.objects.active
    bpy.context.scene.cursor.location = (0, 0, 0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    p.name = name
    p.hide_render = True
    p.location = (0, 0, -1000)
    return p


def place(proto, x, y, rot=0.0, s=1.0):
    o = proto.copy()
    o.hide_render = False
    o.location = (x, y, 0)
    o.rotation_euler = (0, 0, rot)
    o.scale = (s, s, s)
    COL.objects.link(o)
    return o


def free(x, y, r, lots_pad=3.0):
    """True if (x, y) keeps clear of every lot and street, with r metres of room."""
    for n in LOTS:
        x0, y0, x1, y1 = lot_rect(n)
        if x0 - r - lots_pad < x < x1 + r + lots_pad and y0 - r - lots_pad < y < y1 + r + lots_pad:
            return False
    return True


def hides(obj, h, target):
    """Whether an object of height h on the rectangle obj stands in front of the rectangle target and rises into its
    picture. The camera looks along (-x, +y) at 30 deg: an object displaced (dx, dy) toward the camera hides the
    target only above 0.816 * max(dx, dy) metres."""
    ox0, oy0, ox1, oy1 = obj
    tx0, ty0, tx1, ty1 = target
    if ox1 < tx0 - .5 or oy0 > ty1 + .5:
        return False  # the object is on the far side of the target
    dx, dy = max(0.0, ox0 - tx1), max(0.0, ty0 - oy1)
    return h > .816 * max(dx, dy) - .5


# what the background holds that is tall enough to matter: (rectangle, height); and the rectangles of decor sprites
BAKED = []
SPRITE_RECTS = []


def front_clear(ox0, oy0, ox1, oy1, h):
    """Static objects are drawn before the sprites (buildings and decor), so nothing tall may stand in front of one."""
    obj = (ox0, oy0, ox1, oy1)
    return not any(hides(obj, h, lot_rect(n)) for n in LOTS) and not any(hides(obj, h, r) for r in SPRITE_RECTS)


def baked_in_front(rect):
    """Whether something tall already in the background stands in front of rect: a sprite there would be drawn over
    it, so no decor sprite may go there."""
    return any(hides(b, h, rect) for (b, h) in BAKED)


def in_frame(x, y, h=8.0, pad=6.0):
    """Is the ground point (x, y) (or its top at height h) inside the rendered map frame?"""
    x0, y0, x1, y1 = WORLD
    u = (x + y) * .7071
    v = (x - y) * .3536
    umin, umax = (x0 + y0) * .7071, (x1 + y1) * .7071
    vmin, vmax = (x0 - y1) * .3536 - 14 * .866, (x1 - y0) * .3536
    return umin - pad < u < umax + pad and v > vmin - pad and v - h * .866 < vmax + pad


def wall_x(xa, xb, y, h=7.0, t=2.2):
    box(xa, y - t / 2, 0, xb, y + t / 2, h, STONE, bevel=.03)
    BAKED.append(((xa, y - t / 2, xb, y + t / 2), h + .75))
    merl = []
    k = xa + .3
    while k + .55 < xb:
        for yy in (y - t / 2, y + t / 2 - .45):
            merl.append((k, yy, h, k + .55, yy + .45, h + .75))
        k += 1.05
    boxes_mesh(merl, STONE_L, "merlons")


def wall_y(x, ya, yb, h=7.0, t=2.2):
    box(x - t / 2, ya, 0, x + t / 2, yb, h, STONE, bevel=.03)
    BAKED.append(((x - t / 2, ya, x + t / 2, yb), h + .75))
    merl = []
    k = ya + .3
    while k + .55 < yb:
        for xx in (x - t / 2, x + t / 2 - .45):
            merl.append((xx, k, h, xx + .45, k + .55, h + .75))
        k += 1.05
    boxes_mesh(merl, STONE_L, "merlons")


def tower(x, y):
    """A wall tower; a lower one where a full one would hide a lot behind it, none where even that would."""
    if front_clear(x - 2.6, y - 2.6, x + 2.6, y + 2.6, 12.0):
        round_tower(x, y, 2.6, 8.0, wall=STONE, roof=ROOF_SLATE, cone=3.5, nwin=2, pennant=CLOTH)
        BAKED.append(((x - 2.6, y - 2.6, x + 2.6, y + 2.6), 12.0))
    elif front_clear(x - 2.4, y - 2.4, x + 2.4, y + 2.4, 9.5):
        round_tower(x, y, 2.4, 6.0, wall=STONE, roof=ROOF_SLATE, cone=3.0, nwin=1, pennant=CLOTH)
        BAKED.append(((x - 2.4, y - 2.4, x + 2.4, y + 2.4), 9.5))
    else:
        print("skip tower", x, y)


def ship(x, y, rot):
    """A river ship: hull, deck house, a mast with a furled sail; rot 0 lies along the river, pi/2 along a pier.
    Left out where its mast would hide a lot."""
    hx, hy = (7.5, 2.0) if abs(math.sin(rot)) > .7 else (2.0, 7.5)
    rect = (x - hx, y - hy, x + hx, y + hy)
    if not front_clear(*rect, 9.5):
        return
    parts = []
    parts.append(box(-1.9, -7.0, -.4, 1.9, 7.0, 1.1, WOOD, bevel=.35))
    parts.append(box(-1.7, -6.6, 1.1, 1.7, 6.6, 1.3, TIMBER))
    parts.append(box(-1.2, 2.8, 1.3, 1.2, 5.6, 3.0, WOOD, bevel=.05))
    parts.append(box(-1.4, 2.6, 3.0, 1.4, 5.8, 3.2, ROOF_RED))
    parts.append(cyl(0, -.5, 1.3, 9.5, .16, WOOD, verts=10))
    parts.append(beam((-2.6, -.5, 7.6), (2.6, -.5, 7.6), .14, WOOD))
    parts.append(box(-2.4, -.9, 6.9, 2.4, -.1, 7.5, CLOTH_WHITE, bevel=.2))
    place_at = mathutils.Matrix.Translation((x, y, 0)) @ mathutils.Matrix.Rotation(rot, 4, "Z")
    for o in parts:
        o.matrix_basis = place_at @ o.matrix_basis
    BAKED.append((rect, 9.5))


def district_of(x, y):
    for key, ((a, b, c, d), _) in DISTRICTS.items():
        if a <= x < c and b <= y < d:
            return key
    return None


def build_static():
    rnd = random.Random(42)
    # the prototypes first: every bpy primitive call gets slower as the scene grows (16 s a house in the full town)
    house_names = list(B.DECOR_HOUSES)
    tree_names = list(B.DECOR_TREES)
    houses = {n: make_proto((lambda n: lambda: B.decor_house(n))(n), n) for n in house_names}
    trees = [make_proto((lambda n: lambda: B.decor_tree(n))(n), n) for n in tree_names]
    tree_h = [B.DECOR_TREES[n][3] for n in tree_names]
    BUSH = mat_textured("bush", "plaster", (0.08, 0.17, 0.06), (0.04, 0.09, 0.03), scale=2, bump=.6)

    def bush(n, seed):
        r = random.Random(seed)
        for j in range(n):
            sphere(r.uniform(-.6, .6), r.uniform(-.6, .6), .45, r.uniform(.45, .8), BUSH, sub=2, scale=(1, 1, .75))

    def garden():
        box(-1, -.9, 0, 1, .9, .12, DIRT)
        for j in range(4):
            box(-.85 + j * .45, -.75, .12, -.6 + j * .45, .75, .35, LEAF2)
    # bushes and garden beds, instanced like the houses (each bpy primitive call is slow in a big scene)
    bushes = [make_proto((lambda n, sd: lambda: bush(n, sd))(n, sd), f"bush{sd}") for (n, sd) in ((1, 1), (2, 2), (3, 3))]
    bushes.append(make_proto(garden, "garden"))
    # ground, meadow outside the walls
    box(-400, -400, -.2, 400, 400, 0, MEADOW)
    box(WALL_W, WALL_S, -.15, WALL_E, WALL_N, .01, GRASS)
    # river with embankments
    r0, r1 = RIVER
    box(r0, -400, -.6, r1, 400, .02, WATER)
    for xb in (r0 - 1.0, r1):
        box(xb, -400, 0, xb + 1.0, 400, .45, STONE_L)
    # streets inside the walls
    for k, (x0, y0, x1, y1) in enumerate(STREETS):
        # each street a few millimetres above the one before: two coplanar tops at a crossing shadow each other black
        box(x0, y0, 0, x1, y1, .04 + .003 * k, COBBLE_ST)
    box(*SQUARE[:2], 0, *SQUARE[2:], .05, PLAZA)                    # market square
    by0, by1 = BRIDGE_Y
    box(WALL_E - 1.2, by0 + .5, 0, r0 - 1.0, by1 - .5, .035, COBBLE_ST)  # to the bridge
    # roads outside: south from the gate, a lane to the farm, east beyond the bridge
    box(-3, -400, 0, 3, WALL_S - 1.2, .03, DIRT_RD)
    fx0, fy0, fx1, fy1 = lot_rect("farm")
    box(fx1, (fy0 + fy1) / 2 - 2, 0, -3, (fy0 + fy1) / 2 + 2, .03, DIRT_RD)
    box(r1 + 1, by0 + .5, 0, 400, by1 - .5, .03, DIRT_RD)
    # bridge
    box(r0 - 1.6, by0 + .2, 0, r1 + 1.6, by1 - .2, .9, STONE_L, bevel=.05)
    span = r1 - r0
    for k in range(1, int(span // 9) + 1):
        xp = r0 + k * span / (int(span // 9) + 1)
        box(xp - 1.0, by0 - .4, -.6, xp + 1.0, by1 + .4, .8, STONE)  # below the deck, no flicker on top
    for yb in (by0 + .2, by1 - .6):
        box(r0 - 1.6, yb, .9, r1 + 1.6, yb + .4, 1.7, STONE)
    street_lamp(r0 - 1.4, by0 - .4)
    street_lamp(r1 + 1.0, by0 - .4)
    # town walls with the gate and towers; the east wall is open along the Harbour, where the quay meets the river
    gx0, gx1 = lot_rect("city_gate")[0], lot_rect("city_gate")[2]
    wall_x(WALL_W, gx0, WALL_S)
    wall_x(gx1, WALL_E, WALL_S)
    wall_x(WALL_W, WALL_E, WALL_N)
    wall_y(WALL_W, WALL_S, WALL_N)
    wall_y(WALL_E, WALL_S, QUAY_Y[0])
    wall_y(WALL_E, by1 + 2.0, WALL_N)
    towers = [(WALL_W, WALL_S), (WALL_E, WALL_S), (WALL_E, WALL_N), (WALL_W, WALL_N), (WALL_E, by1 + 2.0)]
    towers += [(x, WALL_S) for x in (-55, -25, 30, 65)] + [(x, WALL_N) for x in (-60, -20, 20, 60)]
    towers += [(WALL_W, y) for y in (-60, -20, 20, 60)] + [(WALL_E, y) for y in (70,)]
    for (tx, ty) in towers:
        tower(tx, ty)
    # market square: the temple and the bank face it from the north; fountain, stalls and lamps in front of them
    sx0, sy0, sx1, sy1 = SQUARE
    fountain((sx0 + sx1) / 2, -22.0, r=3.0)
    colours = ((CLOTH_GOLD, CLOTH), (CLOTH_BLUE, CLOTH_WHITE), (CLOTH_GREEN, CLOTH_GOLD), (CLOTH_PURPLE, CLOTH_WHITE))
    for k, (x0, y0) in enumerate(((11, -33), (16, -33), (31, -33), (36, -33), (12, -24), (37, -24), (15, -15), (33, -15),
                                  (20, -30), (28, -30))):
        stall(x0, y0, x0 + 3.0, y0 + 1.5, *colours[k % 4])
    for (lx, ly) in ((sx0 + .8, sy0 + .4), (sx1 - .8, sy0 + .4), (sx0 + .8, -12), (sx1 - .8, -12)):
        street_lamp(lx, ly)
    # the Harbour: three long piers into the river, ships at two of them, boats at the third
    for k, py in enumerate((-78.0, -45.0, -12.0)):
        box(r0 - 1.0, py - 1.7, .35, r0 + 18.0, py + 1.7, .6, WOOD)
        for px in range(int(r0) + 2, int(r0) + 18, 3):
            for dy in (-1.6, 1.6):
                cyl(px, py + dy, -.6, 1.0, .16, WOOD, verts=8)
        if k < 2:
            ship(r0 + 11.0, py + 4.3, math.pi / 2)
        else:
            for (bx, by) in ((r0 + 5.0, py + 3.6), (r0 + 11.0, py - 3.6)):
                o = box(-1.1, -3.6, -.2, 1.1, 3.6, .6, WOOD, bevel=.15)
                o.location = (bx, by, 0)
                o.rotation_euler = (0, 0, math.pi / 2 + .05)
    ship(r0 + span * .62, 62.0, .08)          # one under sail, upriver
    for py in (-90.0, -72.0, -48.0, -22.0, 4.0, 16.0):
        barrel(100.6, py)
        barrel(101.4, py + .6)
        crate(101.0, py + 3.0, .6, rot=.3)


    def bake_or_decor(proto, name, x, y, rect, h, rot=0.0, s=1.0):
        """Bakes the object into the background if it hides no lot; else, with the decor layer, keeps it for a sprite
        of its own (a sprite cannot turn, so a tree there keeps its first rotation). Returns whether it was placed."""
        if front_clear(*rect, h):
            place(proto, x, y, rot, s)
            BAKED.append((rect, h * s))
            return True
        if DECOR_LAYER and not baked_in_front(rect):
            DECOR.append((name, x, y, rect, s))
            SPRITE_RECTS.append(rect)
            return True
        return False

    # fill the town blocks by district: houses of the district's look, trees, else bushes and gardens
    streets = [(x0 - .5, y0 - .5, x1 + .5, y1 + .5) for (x0, y0, x1, y1) in STREETS + [SQUARE]]
    streets += [(WALL_E - 2, by0, RIVER[0], by1)]
    taken = []

    def clear_rect(x0, y0, x1, y1, lot_pad=2.0):
        if x0 < WALL_W + 2.0 or x1 > WALL_E - 2.0 or y0 < WALL_S + 2.0 or y1 > WALL_N - 2.0:
            return False
        for (a, b, c, d) in streets + taken:
            if x0 < c and x1 > a and y0 < d and y1 > b:
                return False
        for n in LOTS:
            a, b, c, d = lot_rect(n)
            if x0 < c + lot_pad and x1 > a - lot_pad and y0 < d + lot_pad and y1 > b - lot_pad:
                return False
        return True

    cands = [(x + rnd.uniform(-.6, .6), y + rnd.uniform(-.6, .6)) for x in range(int(WALL_W) + 3, int(WALL_E) - 3, 3)
             for y in range(int(WALL_S) + 3, int(WALL_N) - 3, 3)]
    count = {"houses": 0, "decor": 0, "trees": 0, "bushes": 0}
    def try_house(name, x, y):
        w, d = B.DECOR_HOUSES[name][:2]
        if not clear_rect(x, y, x + w, y + d):
            return None
        before = len(DECOR)
        if bake_or_decor(houses[name], name, x, y, (x, y, x + w, y + d), B.DECOR_HOUSES[name][7]):
            taken.append((x - .6, y - .6, x + w + .6, y + d + .6))
            count["houses"] += 1
            count["decor"] += len(DECOR) - before
        return True

    # first the large types (warehouses, villas), else the small ones would leave them no room: a spot rolls the
    # district's type, and only a large one is placed now
    rnd.shuffle(cands)
    for (x, y) in cands:
        district = district_of(x, y)
        if district is None:
            continue
        weights, tree_share, density = DISTRICT_LOOK[district]
        name = rnd.choices(list(weights), weights=list(weights.values()))[0]
        if B.DECOR_HOUSES[name][0] >= 9 and rnd.random() < density:
            try_house(name, x, y)
    # then the rest of the houses, so that nothing smaller takes their room: each spot tries the district's types
    rnd.shuffle(cands)
    for (x, y) in cands:
        district = district_of(x, y)
        if district is None:
            continue
        weights, tree_share, density = DISTRICT_LOOK[district]
        if rnd.random() >= density:
            continue
        names = list(weights)
        first = rnd.choices(names, weights=list(weights.values()))[0]
        for name in [first] + sorted((n for n in names if n != first), key=lambda n: B.DECOR_HOUSES[n][0]):
            if try_house(name, x, y):
                break
    # then trees in the gaps, then bushes and garden beds
    rnd.shuffle(cands)
    for (x, y) in cands:
        district = district_of(x, y)
        if district is None:
            continue
        kt = rnd.randrange(len(trees))
        rot, sc = rnd.uniform(0, math.tau), rnd.uniform(.8, 1.1)
        if rnd.random() < DISTRICT_LOOK[district][1] * 2 and clear_rect(x - 2, y - 2, x + 2, y + 2) and \
                bake_or_decor(trees[kt], tree_names[kt], x, y, (x - 2, y - 2, x + 2, y + 2), tree_h[kt], rot, sc):
            taken.append((x - 2, y - 2, x + 2, y + 2))
            count["trees"] += 1
    for (x, y) in cands:
        if count["bushes"] < 500 and clear_rect(x - 1, y - 1, x + 1, y + 1, 1.0) and \
                front_clear(x - 1, y - 1, x + 1, y + 1, 1.3):
            k = rnd.randrange(len(bushes))
            place(bushes[k], x, y, rnd.choice((0.0, math.pi / 2)) if k == len(bushes) - 1 else rnd.uniform(0, math.tau))
            taken.append((x - 1, y - 1, x + 1, y + 1))
            count["bushes"] += 1
    print("fill", count)

    # forest all around, outside the walls, the river, the roads and the fields
    def put_tree(x, y):
        k = rnd.randrange(len(trees))
        x, y = x + rnd.uniform(-1, 1), y + rnd.uniform(-1, 1)
        rot, sc = rnd.uniform(0, math.tau), rnd.uniform(.85, 1.2)
        if in_frame(x, y) and free(x, y, 2.2, 1.5):
            bake_or_decor(trees[k], tree_names[k], x, y, (x - 2, y - 2, x + 2, y + 2), tree_h[k], rot, sc)

    def out_town(x, y):
        return not ((WALL_W - 6 < x < WALL_E + 6 and WALL_S - 6 < y < WALL_N + 6) or (RIVER[0] - 3 < x < RIVER[1] + 3)
                    or (-6 < x < 6 and y < WALL_S) or (fx0 - 48 < x < -6 and fy0 - 30 < y < WALL_S - 6)
                    or (RIVER[1] < x and by0 - 4 < y < by1 + 4))

    # over the whole rectangle of the picture: in_frame() keeps what shows
    y = -320.0
    while y < 320.0:
        x = -320.0 + rnd.uniform(0, 6)
        while x < 320.0:
            if out_town(x, y):
                put_tree(x, y)
            x += 6.0 * rnd.uniform(.8, 1.25)
        y += 6.0 * rnd.uniform(.8, 1.1)
    # fields around the farm
    rows = []
    for k in range(14):
        x = fx0 - 40 + k * 1.6
        rows.append((x, fy0 - 22, -.02, x + .9, WALL_S - 8, .18))
    boxes_mesh(rows, FIELD_B, "crops_a")
    box(fx0 - 41, fy0 - 23, 0, fx0 - 17, WALL_S - 7, .015, FIELD_A)
    rows = []
    for k in range(9):
        yy = fy0 - 20 + k * 1.6
        rows.append((fx1 + 4, yy, -.02, -8, yy + .9, .2))
    boxes_mesh(rows, FIELD_A, "crops_b")
    # a boat further down the river
    o = box(-1.0, -3.0, -.2, 1.0, 3.0, .5, WOOD, bevel=.15)
    o.location = (r0 + span * .3, -120, 0)
    o.rotation_euler = (0, 0, -.04)
    # street lamps along the streets (sparse: each is a light)
    lamps = []
    for (y0, y1) in ((-80, -74), (-42, -36), BRIDGE_Y, (66, 72)):
        lamps += [(x, y0 + .4) for x in range(-90, 95, 24)]
    lamps += [(4.4, y) for y in range(-90, 70, 24)] + [(QUAY[0] + .4, y) for y in range(-90, 25, 20)]
    for (lx, ly) in lamps:
        if free(lx, ly, .3, .3) and front_clear(lx - .3, ly - .3, lx + .6, ly + .3, 3.4):
            street_lamp(lx, ly)


def project(R, center_local, W, H, PX, p):
    L = R.transposed() @ Vector(p)
    return ((L.x - center_local[0]) * PX + W / 2, H / 2 - (L.y - center_local[1]) * PX)


def check_layout():
    """Stops before the render if a lot overlaps a street, the square or another lot."""
    names = sorted(LOTS)
    errors = []
    for i, n in enumerate(names):
        x0, y0, x1, y1 = lot_rect(n)
        for m in names[i + 1:]:
            a, b, c, d = lot_rect(m)
            if x0 < c and x1 > a and y0 < d and y1 > b:
                errors.append(f"{n} overlaps {m}")
        for (a, b, c, d) in STREETS + ([] if n in ON_SQUARE else [SQUARE]):
            if x0 < c - .01 and x1 > a + .01 and y0 < d - .01 and y1 > b + .01 and n != "city_gate":
                errors.append(f"{n} lies on the street {(a, b, c, d)}")
    if errors:
        raise SystemExit("layout: " + "; ".join(errors))


if __name__ == "__main__":
    check_layout()
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    outdir, samples = args[0], int(args[1])
    PX = float(args[2]) if len(args) > 2 else 20.0
    os.makedirs(outdir, exist_ok=True)
    build_static()
    x0, y0, x1, y1 = WORLD
    fit = [(x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 14), (x0, y1, 0)]
    out = os.path.join(outdir, "map_bg.png")
    W, H = setup_render(out, samples=samples, mode="map", margin=0.0, fit_points=fit, px_per_m=PX)
    S = bpy.context.scene
    cam = json.load(open(os.path.join(outdir, "map_bg.json")))
    R = S.camera.rotation_euler.to_matrix()
    lots = {}
    for n, (X, Y) in LOTS.items():
        a, b, c, d = lot_rect(n)
        corners = [project(R, cam["center_local"], W, H, PX, (cx, cy, 0)) for (cx, cy) in ((a, b), (c, b), (c, d), (a, d))]
        ox, oy = project(R, cam["center_local"], W, H, PX, (X, Y, 0))
        lots[n] = {"kind": KIND[n], "world_origin_m": [X, Y], "plot_m": [a, b, c, d],
                   "origin_px": [round(ox, 1), round(oy, 1)],
                   "click_polygon_px": [[round(u, 1), round(v, 1)] for (u, v) in corners],
                   "sort_y": round(max(v for (_, v) in corners), 1)}
    # the decor sprites: where each sits (its origin) and when it is drawn (the lowest corner of its footprint)
    decor = []
    for (name, x, y, (a, b, c, d), sc) in DECOR:
        corners = [project(R, cam["center_local"], W, H, PX, (cx, cy, 0)) for (cx, cy) in ((a, b), (c, b), (c, d), (a, d))]
        ox, oy = project(R, cam["center_local"], W, H, PX, (x, y, 0))
        decor.append({"sprite": name, "origin_px": [round(ox, 1), round(oy, 1)], "scale": round(sc, 3),
                      "sort_y": round(max(v for (_, v) in corners), 1)})
    # stage 6a: the districts as areas on the map, and where their names stand
    districts = {}
    for key, ((a, b, c, d), (lx, ly)) in DISTRICTS.items():
        corners = [project(R, cam["center_local"], W, H, PX, (cx, cy, 0)) for (cx, cy) in ((a, b), (c, b), (c, d), (a, d))]
        ux, uy = project(R, cam["center_local"], W, H, PX, (lx, ly, 0))
        districts[key] = {"world_m": [a, b, c, d], "polygon_px": [[round(u, 1), round(v, 1)] for (u, v) in corners],
                          "label_px": [round(ux, 1), round(uy, 1)]}
    json.dump({"map_px_per_m": PX, "map_size_px": [W, H], "zoom_1_uses": "lod50 sprites (20 px/m)",
               "draw": "map_bg, then sprites ascending by sort_y (top-left = origin_px - sprite.anchor_px * scale), then aura layer",
               "lots": lots, "districts": districts, "decor": decor}, open(os.path.join(outdir, "map_layout.json"), "w"), indent=1)
    print("MAP", W, H, "objects", len(S.objects))
    render()
