"""Town map background (everything except the interactive buildings) + layout data for the engine.

    python town_map.py <out_dir> <samples> [px_per_m]

Writes <out_dir>/map_bg.png, <out_dir>/map_bg.json (camera) and <out_dir>/map_layout.json (lots).
Interactive buildings are separate sprites (full/, lod50/, lod25/) drawn on top, sorted by "sort_y".
Lots stay empty ground here so a brothel slot that is not bought yet simply shows grass.
"""
import sys, os, math, random, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buildings as B
from lib import *  # noqa
from mathutils import Vector

# ------------------------------------------------------------------ layout (world metres; front of every lot faces -y)
LOTS = {
    "city_gate": (4.0, -56.0),
    "prison": (-33.0, -29.0),
    "slave_market": (-12.5, -30.5),
    "arena": (24.0, -28.0),
    "clinic": (-34.0, -1.0),
    "shop": (-11.0, -1.0),
    "bank": (-11.0, 29.0),
    "town_hall": (21.0, 29.0),
    "centre": (-34.0, 28.0),
    "studio": (40.0, 30.0),
    "golden_rose": (-43.0, 57.8),
    "brothel_2": (-29.5, 57.8),
    "brothel_3": (-16.0, 57.8),
    "brothel_4": (-2.5, 57.8),
    "brothel_5": (11.0, 57.8),
    "brothel_6": (24.5, 57.8),
    "brothel_7": (38.0, 57.8),
    "player_house": (84.0, 10.0),
    "farm": (-30.0, -80.0),
}
PLOTS = {  # plot rectangles relative to each building's origin (from buildings.py)
    "golden_rose": (-3.2, -7.8, 8.6, 2.8), "brothel_2": (-3.2, -7.8, 8.6, 2.8), "brothel_3": (-3.2, -7.8, 8.6, 2.8),
    "brothel_4": (-3.2, -7.8, 7.6, 2.8), "brothel_5": (-3.2, -7.8, 9.6, 2.8), "brothel_6": (-3.2, -7.8, 8.6, 2.8),
    "brothel_7": (-3.2, -7.8, 9.6, 2.8), "town_hall": (-8.5, -8.5, 8.5, 4.5), "bank": (-7.0, -9.0, 7.0, 6.0),
    "prison": (-9.0, -11.0, 9.5, 8.0), "city_gate": (-9.0, -6.5, 9.0, 4.5), "arena": (-12.8, -12.0, 12.8, 10.0),
    "clinic": (-9.0, -9.0, 9.5, 7.5), "studio": (-9.5, -9.5, 9.0, 7.5), "centre": (-9.5, -8.0, 9.5, 8.5),
    "farm": (-12.0, -10.0, 12.0, 9.0), "player_house": (-8.0, -9.5, 9.5, 5.0), "shop": (-9.0, -8.0, 7.5, 6.5),
    "slave_market": (-9.5, -9.5, 9.5, 8.5),
}
KIND = {"golden_rose": "brothel", "town_hall": "service", "bank": "service", "prison": "service", "city_gate": "service",
        "shop": "service", "slave_market": "service", "arena": "ownable", "clinic": "ownable", "studio": "ownable",
        "centre": "ownable", "farm": "ownable", "player_house": "home"}
for i in range(2, 8):
    KIND[f"brothel_{i}"] = "brothel"
WORLD = (-70.0, -100.0, 100.0, 80.0)   # map area the camera frames
WALL_S, WALL_N, WALL_W, WALL_E = -56.0, 72.0, -52.0, 61.0
RIVER = (64.0, 74.0)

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


def front_clear(ox0, oy0, ox1, oy1, h):
    """Static objects are drawn before the building sprites, so nothing tall may stand in front of a lot.
    The camera looks along (-x, +y) at 30 deg: an object displaced (dx, dy) toward the camera hides the lot
    only above 0.816 * max(dx, dy) metres."""
    for n in LOTS:
        lx0, ly0, lx1, ly1 = lot_rect(n)
        if ox1 < lx0 - .5 or oy0 > ly1 + .5:
            continue  # object is on the far side of this lot
        dx, dy = max(0.0, ox0 - lx1), max(0.0, ly0 - oy1)
        if h > .816 * max(dx, dy) - .5:
            return False
    return True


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
    merl = []
    k = xa + .3
    while k + .55 < xb:
        for yy in (y - t / 2, y + t / 2 - .45):
            merl.append((k, yy, h, k + .55, yy + .45, h + .75))
        k += 1.05
    boxes_mesh(merl, STONE_L, "merlons")


def wall_y(x, ya, yb, h=7.0, t=2.2):
    box(x - t / 2, ya, 0, x + t / 2, yb, h, STONE, bevel=.03)
    merl = []
    k = ya + .3
    while k + .55 < yb:
        for xx in (x - t / 2, x + t / 2 - .45):
            merl.append((xx, k, h, xx + .45, k + .55, h + .75))
        k += 1.05
    boxes_mesh(merl, STONE_L, "merlons")


def tower(x, y):
    if not front_clear(x - 2.6, y - 2.6, x + 2.6, y + 2.6, 12.0):
        print("skip tower", x, y)
        return
    round_tower(x, y, 2.6, 8.0, wall=STONE, roof=ROOF_SLATE, cone=3.5, nwin=2, pennant=CLOTH)


def build_static():
    rnd = random.Random(42)
    # ground, meadow outside the walls
    box(-400, -400, -.2, 400, 400, 0, MEADOW)
    box(WALL_W, WALL_S, -.15, WALL_E, WALL_N, .01, GRASS)
    # river with embankments
    r0, r1 = RIVER
    box(r0, -400, -.6, r1, 400, .02, WATER)
    for xb in (r0 - 1.0, r1):
        box(xb, -400, 0, xb + 1.0, 400, .45, STONE_L)
    # streets inside the walls
    for (y0, y1) in ((-46, -40), (-16, -10), (14, 20), (44, 50)):
        box(WALL_W + 1.2, y0, 0, WALL_E - 1.2, y1, .04, COBBLE_ST)
    box(0, WALL_S + 1.2, 0, 8, 50, .045, COBBLE_ST)                 # main road
    box(-22.8, -40, 0, -21.2, -10, .045, COBBLE_ST)                 # alleys
    box(-24.2, -10, 0, -21.2, 14, .045, COBBLE_ST)
    box(-24.2, 20, 0, -19.2, 44, .045, COBBLE_ST)
    box(29.6, 20, 0, 30.4, 44, .045, COBBLE_ST)
    box(9, -10, 0, 36, 14, .05, PLAZA)                              # market square
    box(WALL_E - 1.2, 14.5, 0, r0 - 1.0, 19.5, .045, COBBLE_ST)      # to the bridge
    # roads outside
    box(1, -400, 0, 7, WALL_S - 1.2, .03, DIRT_RD)
    box(-18, -86, 0, 1, -82, .03, DIRT_RD)                           # lane to the farm
    box(r1 + 1, 14.5, 0, 99, 19.5, .03, DIRT_RD)
    box(95, -6.0, 0, 99, 14.5, .03, DIRT_RD)
    box(80, -6.0, 0, 95, -2.0, .03, DIRT_RD)
    # bridge
    box(r0 - 1.6, 14.2, 0, r1 + 1.6, 19.8, .9, STONE_L, bevel=.05)
    for xp in (66.5, 71.5):
        box(xp - .8, 14.2, -.6, xp + .8, 19.8, .9, STONE)
    for yb in (14.2, 19.4):
        box(r0 - 1.6, yb, .9, r1 + 1.6, yb + .4, 1.7, STONE)
    street_lamp(r0 - 1.4, 13.6)
    street_lamp(r1 + 1.0, 13.6)
    # town walls with gates and towers
    gx0, gx1 = lot_rect("city_gate")[0], lot_rect("city_gate")[2]
    wall_x(WALL_W, gx0, WALL_S)
    wall_x(gx1, WALL_E, WALL_S)
    wall_x(WALL_W, WALL_E, WALL_N)
    wall_y(WALL_W, WALL_S, WALL_N)
    wall_y(WALL_E, WALL_S, 12.0)
    wall_y(WALL_E, 22.0, WALL_N)
    for (tx, ty) in ((WALL_W, WALL_S), (WALL_E, WALL_S), (WALL_E, WALL_N), (WALL_W, WALL_N), (-24, WALL_S), (34, WALL_S),
                     (WALL_W, 6), (WALL_E, -22), (WALL_E, 8.0), (-10, WALL_N), (30, WALL_N), (WALL_W, 40)):
        tower(tx, ty)
    # market square: fountain, stalls, lamps, trees
    fountain(22.5, 1.5, r=3.0)
    stall(12.0, -8.5, 15.0, -7.0, CLOTH_GOLD, CLOTH)
    stall(29.5, -8.5, 32.5, -7.0, CLOTH_BLUE, CLOTH_WHITE)
    stall(12.0, 6.5, 15.0, 8.0, CLOTH_GREEN, CLOTH_GOLD)
    stall(29.5, 6.5, 32.5, 8.0, CLOTH_PURPLE, CLOTH_WHITE)
    for (lx, ly) in ((9.5, -9.5), (35.2, -9.5), (9.5, 13.2), (35.2, 13.2)):
        street_lamp(lx, ly)
    # filler houses and trees: prototypes instanced many times
    houses = [
        make_proto(lambda: house(0, 0, 6.0, 5.0, 1, PLASTER, ROOF_RED, rise=2.6, seed=101), "h_a"),
        make_proto(lambda: house(0, 0, 7.0, 5.5, 2, PLASTER_B, ROOF_SLATE, rise=3.0, seed=102), "h_b"),
        make_proto(lambda: house(0, 0, 5.0, 5.0, 1, PLASTER_ROSE, ROOF, rise=2.4, seed=103), "h_c"),
        make_proto(lambda: house(0, 0, 8.0, 6.0, 2, PLASTER, ROOF_RED, rise=3.2, seed=104), "h_d"),
        make_proto(lambda: house(0, 0, 5.5, 4.5, 1, PLASTER_B, ROOF_RED, rise=2.4, seed=105), "h_e"),
    ]
    house_h = [7.4, 10.6, 7.0, 11.0, 7.0]
    trees = [make_proto(lambda: tree(0, 0, h, r, m), f"t{k}") for k, (h, r, m) in
             enumerate(((6.0, 2.0, LEAF), (5.0, 1.7, LEAF2), (7.0, 2.3, LEAF), (4.2, 1.5, LEAF2)))]
    tree_h = [8.0, 6.7, 9.3, 5.7]

    def put_house(x, y, k=None):
        k = rnd.randrange(len(houses)) if k is None else k
        w, d = ((6, 5), (7, 5.5), (5, 5), (8, 6), (5.5, 4.5))[k]
        cx, cy = x + w / 2, y + d / 2
        if free(cx, cy, max(w, d) / 2, 1.0) and front_clear(x, y, x + w, y + d, house_h[k]):
            place(houses[k], x, y)
            return True
        return False

    # houses behind the brothel row, outside the west wall and east of the plaza
    for k, x in enumerate(range(-48, 56, 9)):
        put_house(x, 62.5, k % 5)
    for y in range(-48, 64, 10):
        put_house(-64, y)
        put_house(-75, y + 4)
    for (x, y) in ((40, -8), (48, 0), (40, 4), (49, -36), (49, -27)):
        put_house(x, y)
    for (x, y) in ((-46, -53.5), (-37, -53.5), (18, -53.5), (28, -53.5), (44, -53.5)):
        put_house(x, y, 4)
    # village houses along the outer road and across the river
    for (x, y) in ((10, -70), (10, -82), (14, -92), (12, -104), (82, -20), (90, -34), (78, 30), (88, 26)):
        put_house(x, y)

    # fill the town blocks: houses where they cannot hide a lot, else trees, else bushes and gardens
    streets = [(WALL_W, y0 - .5, WALL_E, y1 + .5) for (y0, y1) in ((-46, -40), (-16, -10), (14, 20), (44, 50))]
    streets += [(-.5, WALL_S, 8.5, 50.5), (-23.3, -40, -20.7, -10), (-24.7, -10, -20.7, 14), (-24.7, 20, -18.7, 44),
                (29.1, 20, 30.9, 44), (8.5, -10.5, 36.5, 14.5), (WALL_E - 2, 14, RIVER[0], 20)]
    taken = []
    def clear_rect(x0, y0, x1, y1):
        if x0 < WALL_W + 2.0 or x1 > WALL_E - 2.0 or y0 < WALL_S + 2.0 or y1 > WALL_N - 2.0:
            return False
        for (a, b, c, d) in streets + taken:
            if x0 < c and x1 > a and y0 < d and y1 > b:
                return False
        for n in LOTS:
            a, b, c, d = lot_rect(n)
            if x0 < c + 1.0 and x1 > a - 1.0 and y0 < d + 1.0 and y1 > b - 1.0:
                return False
        return True
    cands = [(x + rnd.uniform(-1, 1), y + rnd.uniform(-1, 1)) for x in range(int(WALL_W) + 3, int(WALL_E) - 3, 3)
             for y in range(int(WALL_S) + 3, int(WALL_N) - 3, 3)]
    rnd.shuffle(cands)
    BUSH = mat_textured("bush", "plaster", (0.08, 0.17, 0.06), (0.04, 0.09, 0.03), scale=2, bump=.6)
    n_h = n_t = n_b = 0
    for (x, y) in cands:
        k = rnd.randrange(len(houses))
        w, d = ((6, 5), (7, 5.5), (5, 5), (8, 6), (5.5, 4.5))[k]
        if n_h < 30 and clear_rect(x, y, x + w, y + d) and front_clear(x, y, x + w, y + d, house_h[k]):
            place(houses[k], x, y)
            taken.append((x - .5, y - .5, x + w + .5, y + d + .5))
            n_h += 1
            continue
        kt = rnd.randrange(len(trees))
        if n_t < 70 and clear_rect(x - 2, y - 2, x + 2, y + 2) and front_clear(x - 2, y - 2, x + 2, y + 2, tree_h[kt]):
            place(trees[kt], x, y, rnd.uniform(0, math.tau), rnd.uniform(.8, 1.1))
            taken.append((x - 2, y - 2, x + 2, y + 2))
            n_t += 1
            continue
        if n_b < 120 and clear_rect(x - 1, y - 1, x + 1, y + 1) and front_clear(x - 1, y - 1, x + 1, y + 1, 1.3):
            if rnd.random() < .7:
                for j in range(rnd.randint(1, 3)):
                    sphere(x + rnd.uniform(-.6, .6), y + rnd.uniform(-.6, .6), .45, rnd.uniform(.45, .8), BUSH, sub=2, scale=(1, 1, .75))
            else:
                box(x - 1, y - .9, 0, x + 1, y + .9, .12, DIRT)
                for j in range(4):
                    box(x - .85 + j * .45, y - .75, .12, x - .6 + j * .45, y + .75, .35, LEAF2)
            taken.append((x - 1, y - 1, x + 1, y + 1))
            n_b += 1
    print("fill", n_h, n_t, n_b)
    # trees: forest beyond the frame edges, orchards, a few in the town
    def put_tree(x, y):
        k = rnd.randrange(len(trees))
        if in_frame(x, y) and free(x, y, 2.2, 1.5) and front_clear(x - 2, y - 2, x + 2, y + 2, tree_h[k]):
            place(trees[k], x + rnd.uniform(-1, 1), y + rnd.uniform(-1, 1), rnd.uniform(0, math.tau), rnd.uniform(.85, 1.2))

    def forest(x0, y0, x1, y1, step=5.5, keep=lambda x, y: True):
        y = y0
        while y < y1:
            x = x0 + rnd.uniform(0, step)
            while x < x1:
                if keep(x, y):
                    put_tree(x, y)
                x += step * rnd.uniform(.8, 1.25)
            y += step * rnd.uniform(.8, 1.1)

    def out_town(x, y):
        return not ((WALL_W - 4 < x < WALL_E + 4 and WALL_S - 4 < y < WALL_N + 4) or (RIVER[0] - 3 < x < RIVER[1] + 3)
                    or (-1 < x < 9 and y < WALL_S) or (-66 < x < 0 and -108 < y < -62) or (74 < x < 101 and -9 < y < 22))
    forest(-190, -60, -82, 240, keep=out_town)          # west (far side)
    forest(-82, 72, 260, 240, keep=out_town)             # north (far side)
    forest(104, -60, 260, 72, keep=out_town)             # east beyond the estate
    forest(-60, -250, 260, -108, keep=out_town)          # south
    forest(-190, -250, -60, -60, keep=out_town)
    forest(76, -108, 104, -40, step=7.0, keep=out_town)
    forest(12, -100, 58, -62, step=9.0, keep=lambda x, y: out_town(x, y) and not (0 < x < 9))
    for (x, y) in ((-45, 10), (-45, 16), (-20, 10), (-2, 10), (40, 15), (52, 15), (-46, -20), (55, -45), (-30, -50), (38, -50)):
        put_tree(x, y)
    # fields around the farm
    fx0, fy0, fx1, fy1 = lot_rect("farm")
    rows = []
    for k in range(12):
        x = -62 + k * 1.6
        rows.append((x, -100, -.02, x + .9, -66, .18))
    boxes_mesh(rows, FIELD_B, "crops_a")
    box(-63, -101, 0, -43, -65, .015, FIELD_A)
    rows = []
    for k in range(10):
        y = -104 + k * 1.6
        rows.append((-16, y, -.02, -1, y + .9, .2))
    boxes_mesh(rows, FIELD_A, "crops_b")
    # boats and a jetty on the river
    for (by, rot) in ((-30, .05), (40, -.04)):
        o = box(-1.0, -3.0, -.2, 1.0, 3.0, .5, WOOD, bevel=.15)
        o.location = (69, by, 0)
        o.rotation_euler = (0, 0, rot)
    box(r1, -42, .3, r1 + 4, -39, .5, WOOD)
    # street lamps along the streets (sparse: each is a light)
    for (lx, ly) in ((-40, -45.6), (-6, -45.6), (40, -45.6), (-40, -15.6), (40, -15.6), (-40, 14.4), (-2, 14.4),
                     (10, 44.4), (-30, 44.4), (40, 44.4), (8.4, -50), (8.4, 0), (8.4, 30)):
        if free(lx, ly, .3, .3) and front_clear(lx - .3, ly - .3, lx + .6, ly + .3, 3.4):
            street_lamp(lx, ly)


def project(R, center_local, W, H, PX, p):
    L = R.transposed() @ Vector(p)
    return ((L.x - center_local[0]) * PX + W / 2, H / 2 - (L.y - center_local[1]) * PX)


if __name__ == "__main__":
    outdir, samples = sys.argv[1], int(sys.argv[2])
    PX = float(sys.argv[3]) if len(sys.argv) > 3 else 20.0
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
    json.dump({"map_px_per_m": PX, "map_size_px": [W, H], "zoom_1_uses": "lod50 sprites (20 px/m)",
               "draw": "map_bg, then sprites ascending by sort_y (top-left = origin_px - sprite.anchor_px * scale), then aura layer",
               "lots": lots}, open(os.path.join(outdir, "map_layout.json"), "w"), indent=1)
    print("MAP", W, H, "objects", len(S.objects))
    render()
