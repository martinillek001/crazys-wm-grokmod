"""Fantasy town buildings for the WhoreMaster map. One building per run:

    python buildings.py <name> <out.png> <samples>
"""
import sys, os, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa


PLOT = []


def plot(x0, y0, x1, y1, m=COBBLE):
    """Paved pad the building stands on, with a stone curb."""
    PLOT[:] = [x0, y0, x1, y1]
    box(x0, y0, 0, x1, y1, .08, m)
    for (a, b, c, d) in ((x0, y0, x1, y0 + .25), (x0, y1 - .25, x1, y1), (x0, y0, x0 + .25, y1), (x1 - .25, y0, x1, y1)):
        box(a, b, 0, c, d, .16, STONE_L, bevel=.03)


# ------------------------------------------------------------------ brothel (The Golden Rose + variants)
def brothel(wall=PLASTER_ROSE, roof=ROOF, cloth=CLOTH, canopy=CLOTH_PINK, turret="cone", seed=3, emblem=(1, .2, .35),
            floors=2, width=8.0, dormers=2):
    MX0, MY0, MW, MD = -2.0, -4.2, width, 6.0
    plot(MX0 - 1.2, MY0 - 3.6, MX0 + MW + 2.6, MY0 + MD + 1.0)
    top, (fx0, fx1, fy0, fy1, zroof) = house(MX0, MY0, MW, MD, floors, wall, roof, rise=3.6, jetty=.4, main=True, seed=seed)
    for zt in [3.0 + k * 2.6 for k in range(floors)]:
        beam((fx0, fy0 - .12, zt), (fx1, fy0 - .12, zt), .07, GOLD)
        beam((fx1 + .12, fy0, zt), (fx1 + .12, fy1, zt), .07, GOLD)
    TX, TY = fx1 + .2, fy0 - .2
    if turret in ("cone", "onion"):
        cyl(TX, TY, 0, 3.0, 1.45, STONE, verts=32)
        cyl(TX, TY, 3.0, 3.25, 1.6, STONE_L, verts=32)
        cyl(TX, TY, 3.25, zroof + 1.2, 1.4, wall, verts=32)
        for zz in (3.25, zroof - 1.3, zroof + 1.0):
            cyl(TX, TY, zz, zz + .18, 1.46, TIMBER, verts=32)
        for i in range(10):
            a = i / 10 * math.tau
            beam((TX + math.cos(a) * 1.42, TY + math.sin(a) * 1.42, 3.25), (TX + math.cos(a) * 1.42, TY + math.sin(a) * 1.42, zroof + 1.2), .12, TIMBER)
        for zc in [4.6 + k * 2.6 for k in range(floors)]:
            for a in (-math.pi * .5, -math.pi * .2, math.pi * .1):
                wx, wy = TX + math.cos(a) * 1.45, TY + math.sin(a) * 1.45
                o = box(-.33, -.06, -.5, .33, .06, .5, GLASS_ROSE if zc > 5 else GLASS)
                o.location = (wx, wy, zc)
                o.rotation_euler = (0, 0, a + math.pi / 2)
                for (mx0, mz0, mx1, mz1) in ((-.03, -.5, .03, .5), (-.33, -.03, .33, .03), (-.4, .5, .4, .58), (-.4, -.5, -.33, .5), (.33, -.5, .4, .5)):
                    mm = box(mx0, -.1, mz0, mx1, .1, mz1, TIMBER)
                    mm.location = (wx, wy, zc)
                    mm.rotation_euler = (0, 0, a + math.pi / 2)
        cyl(TX, TY, zroof + 1.2, zroof + 1.45, 1.75, TIMBER, verts=32)
        if turret == "cone":
            cyl(TX, TY, zroof + 1.45, zroof + 6.4, 1.9, roof, verts=32, r2=0.02)
            cyl(TX, TY, zroof + 6.3, zroof + 7.0, .05, GOLD, verts=8)
            sphere(TX, TY, zroof + 6.6, .14, GOLD)
            poly([(TX, TY, zroof + 7.0), (TX + 1.1, TY - .2, zroof + 6.85), (TX, TY, zroof + 6.6)], [(0, 1, 2)], cloth)
        else:
            onion_dome(TX, TY, zroof + 1.4, 1.45, m=GOLD)
    elif turret == "square":
        box(TX - 1.4, TY - 1.4, 0, TX + 1.4, TY + 1.4, zroof + 2.0, STONE, bevel=.03)
        for zc in [4.6 + k * 2.6 for k in range(floors + 1)]:
            window_y(TX, TY - 1.45, zc, .55, .9, glass=GLASS_ROSE)
            window_x(TX + 1.45, TY, zc, .55, .9, glass=GLASS)
        crenellate(TX - 1.5, TY - 1.5, TX + 1.5, TY + 1.5, zroof + 2.0, step=.95, size=.45)
        pyramid_roof(TX - 1.2, TY - 1.2, TX + 1.2, TY + 1.2, zroof + 2.3, 3.5, roof)
    for dxm in [MX0 + MW * (k + 1) / (dormers + 1) for k in range(dormers)]:
        dz = zroof + .9
        box(dxm - .65, fy0 + 1.0, zroof + .2, dxm + .65, fy0 + 2.4, dz + 1.1, wall)
        window_y(dxm, fy0 + .98, dz + .45, .55, .7, glass=GLASS)
        poly([(dxm - .65, fy0 + 1.0, dz + 1.1), (dxm + .65, fy0 + 1.0, dz + 1.1), (dxm, fy0 + 1.0, dz + 1.8)], [(0, 1, 2)], wall)
        poly([(dxm - .85, fy0 + .85, dz + 1.0), (dxm, fy0 + .85, dz + 1.85), (dxm, fy0 + 2.6, dz + 1.85), (dxm - .85, fy0 + 2.6, dz + 1.0)], [(0, 1, 2, 3)], roof)
        poly([(dxm + .85, fy0 + .85, dz + 1.0), (dxm + .85, fy0 + 2.6, dz + 1.0), (dxm, fy0 + 2.6, dz + 1.85), (dxm, fy0 + .85, dz + 1.85)], [(0, 1, 2, 3)], roof)
    dx = MX0 + MW / 2
    poly([(dx - 1.6, MY0 - .05, 3.3), (dx + 1.6, MY0 - .05, 3.3), (dx + 1.6, MY0 - 1.6, 2.75), (dx - 1.6, MY0 - 1.6, 2.75)], [(0, 1, 2, 3)], canopy)
    for k in range(9):
        xx = dx - 1.6 + (k + .5) * 3.2 / 9
        sphere(xx, MY0 - 1.62, 2.7, .19, canopy, sub=2, scale=(1, .3, .7))
    for k in (-1, 1):
        beam((dx + k * 1.55, MY0 - 1.55, 0.08), (dx + k * 1.55, MY0 - 1.55, 2.75), .1, IRON)
    lantern(dx - 1.25, MY0 - .45, 2.15, (0, -1), light=70)
    lantern(dx + 1.25, MY0 - .45, 2.15, (0, -1), light=70)
    beam((MX0 + MW + .2, MY0 - 2.2, 3.7), (MX0 + MW + .2, MY0 - 3.3, 3.7), .07, IRON)
    box(MX0 + MW + .17, MY0 - 3.2, 2.85, MX0 + MW + .23, MY0 - 2.3, 3.55, WOOD, bevel=.03)
    box(MX0 + MW + .14, MY0 - 3.05, 2.98, MX0 + MW + .26, MY0 - 2.45, 3.42, GOLD, bevel=.02)
    sphere(MX0 + MW + .12, MY0 - 2.75, 3.2, .17, mat_basic("emb%d" % seed, tuple(c * .8 for c in emblem), emit=emblem, emit_strength=3))
    by = fy0 - .1
    for bx in (MX0 + 1.0, MX0 + MW - 1.0):
        wall_banner_y(bx, by, 5.0 + 2.6, cloth, w=.7, l=2.6)
    bz = 3.0
    box(MX0 - .2, MY0 - 1.5, bz - .1, MX0 + 2.6, MY0 - .4, bz + .05, WOOD)
    for k in range(12):
        beam((MX0 - .15 + k * .24, MY0 - 1.45, bz), (MX0 - .15 + k * .24, MY0 - 1.45, bz + .9), .05, TIMBER)
    beam((MX0 - .2, MY0 - 1.45, bz + .92), (MX0 + 2.6, MY0 - 1.45, bz + .92), .09, TIMBER)
    for k in range(5):
        sphere(MX0 + .1 + k * .6, MY0 - 1.35, bz + 1.0, .16, FLOWER if k % 2 else FLOWER2, sub=1)
    for k in range(int(MW) - 1):
        sphere(MX0 + .4 + k * 1.0, MY0 - .75, .3, .28, LEAF, sub=2, scale=(1.3, .8, .7))
        sphere(MX0 + .5 + k * 1.0, MY0 - .8, .5, .09, FLOWER if k % 2 else FLOWER2, sub=1)
    barrel(MX0 + MW + 1.6, MY0 + MD - .6)
    barrel(MX0 + MW + 1.7, MY0 + MD - 1.4, r=.3, h=.7)
    crate(MX0 + MW + 1.5, MY0 + 1.0)


# ------------------------------------------------------------------ town hall (Mayor)
def town_hall():
    x0, x1, y0, y1 = -7.0, 7.0, -3.5, 3.5
    plot(x0 - 1.5, y0 - 5.0, x1 + 1.5, y1 + 1.0)
    box(x0 - .2, y0 - .2, 0, x1 + .2, y1 + .2, .5, STONE_L, bevel=.04)
    box(x0, y0, .5, x1, y1, 4.6, STONE, bevel=.03)
    box(x0 - .1, y0 - .1, 4.6, x1 + .1, y1 + .1, 4.9, STONE_L)
    box(x0, y0, 4.9, x1, y1, 8.6, PLASTER_B, bevel=.02)
    box(x0 - .15, y0 - .15, 8.6, x1 + .15, y1 + .15, 8.95, STONE_L)
    # arcade on the ground floor front
    for k in range(5):
        xc = x0 + 1.4 + k * 2.8
        if abs(xc) < 1.5:
            continue
        arch_opening(xc, y0, .5, 1.8, 3.3, inner=GLASS)
    # upper windows front + side, tall with pointed look
    for k in range(6):
        xc = x0 + 1.2 + k * 2.32
        if abs(xc) < 1.8:
            continue
        window_y(xc, y0 - .02, 6.8, .8, 2.0, glass=GLASS, frame=STONE_L)
        wall_banner_y(xc + 1.16, y0 - .02, 8.4, CLOTH_BLUE, w=.55, l=2.6, emblem=GOLD) if k in (0, 4) else None
    for k in range(3):
        yc = y0 + 1.2 + k * 2.3
        window_x(x1 + .02, yc, 6.8, .8, 2.0, glass=GLASS, frame=STONE_L)
        arch_opening(yc, x1, .5, 1.5, 3.0, inner=GLASS, axis="x", face=1)
    tiled_roof_x(x0 - .15, x1 + .15, y0 - .15, y1 + .15, 8.95, 3.4, ROOF_SLATE)
    gable_tri_x(x1 + .15, y0 - .15, y1 + .15, 8.95, 3.4, STONE)
    gable_tri_x(x0 - .15, y0 - .15, y1 + .15, 8.95, 3.4, STONE)
    window_x(x1 + .2, 0, 10.0, .7, .9)
    # central clock tower
    tx0, tx1, ty0, ty1 = -1.7, 1.7, y0 - 1.6, y0 + 1.8
    box(tx0, ty0, 0, tx1, ty1, 15.0, STONE_L, bevel=.04)
    for (a, b) in ((tx0, ty0), (tx1, ty0), (tx1, ty1)):
        box(a - .2, b - .2, 0, a + .2, b + .2, 15.0, STONE, bevel=.03)
    arch_opening(0, ty0, .5, 2.2, 3.8, m=STONE, inner=WOOD)
    window_y(0, ty0 - .02, 7.0, .7, 1.6, glass=GLASS, frame=STONE)
    window_x(tx1 + .02, (ty0 + ty1) / 2, 7.0, .7, 1.6, glass=GLASS, frame=STONE)
    # clock faces
    clock = mat_basic("clock", (0.9, 0.8, 0.55), emit=(1.0, 0.82, 0.5), emit_strength=2.5)
    for axis in ("y", "x"):
        if axis == "y":
            bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=1.2, depth=.12, location=(0, ty0 - .08, 11.0), rotation=(math.pi / 2, 0, 0))
        else:
            bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=1.2, depth=.12, location=(tx1 + .08, (ty0 + ty1) / 2, 11.0), rotation=(0, math.pi / 2, 0))
        link(bpy.context.object, clock)
        if axis == "y":
            bpy.ops.mesh.primitive_torus_add(major_radius=1.25, minor_radius=.1, location=(0, ty0 - .14, 11.0), rotation=(math.pi / 2, 0, 0))
            link(bpy.context.object, GOLD)
            beam((0, ty0 - .2, 11.0), (0, ty0 - .2, 11.8), .08, IRON)
            beam((0, ty0 - .2, 11.0), (.55, ty0 - .2, 11.2), .08, IRON)
        else:
            bpy.ops.mesh.primitive_torus_add(major_radius=1.25, minor_radius=.1, location=(tx1 + .14, (ty0 + ty1) / 2, 11.0), rotation=(0, math.pi / 2, 0))
            link(bpy.context.object, GOLD)
            beam((tx1 + .2, (ty0 + ty1) / 2, 11.0), (tx1 + .2, (ty0 + ty1) / 2, 11.8), .08, IRON)
    box(tx0 - .2, ty0 - .2, 15.0, tx1 + .2, ty1 + .2, 15.35, STONE)
    # open belfry
    for (a, b) in ((tx0, ty0), (tx1, ty0), (tx1, ty1), (tx0, ty1)):
        box(a - .05, b - .05, 15.35, a + .45 * (1 if a == tx0 else -1), b + .45 * (1 if b == ty0 else -1), 18.0, STONE_L)
    cyl(0, (ty0 + ty1) / 2, 16.2, 17.4, .7, GOLD, verts=24, r2=.3)
    point_light(0, (ty0 + ty1) / 2, 16.5, 60, (1.0, .6, .3))
    box(tx0 - .25, ty0 - .25, 18.0, tx1 + .25, ty1 + .25, 18.4, STONE)
    pyramid_roof(tx0, ty0, tx1, ty1, 18.4, 6.5, ROOF_SLATE)
    poly([(0, (ty0 + ty1) / 2, 25.6), (1.6, (ty0 + ty1) / 2 - .3, 25.35), (0, (ty0 + ty1) / 2, 25.0)], [(0, 1, 2)], CLOTH_BLUE)
    crystal(0, (ty0 + ty1) / 2, 26.4, .55, MAGIC, light=200)
    # corner turrets
    for (cx, cy) in ((x1, y0), (x0, y0)):
        round_tower(cx, cy, 1.1, 10.5, wall=STONE_L, roof=ROOF_SLATE, cone=3.2, nwin=2, pennant=CLOTH_BLUE)
    # steps and braziers
    for i in range(4):
        box(-2.6 + i * .2, ty0 - 1.9 + i * .45, 0, 2.6 - i * .2, ty0 + .1, .13 * (i + 1), STONE_L)
    brazier(-3.2, ty0 - 1.5)
    brazier(3.2, ty0 - 1.5)
    banner_pole(x0 - .8, y0 - 3.5, 6.0, CLOTH_BLUE)
    banner_pole(x1 + .2, y0 - 3.5, 6.0, CLOTH_BLUE)


# ------------------------------------------------------------------ bank
def bank():
    x0, x1, y0, y1 = -5.5, 5.5, -4.0, 5.0
    plot(x0 - 1.5, y0 - 5.0, x1 + 1.5, y1 + 1.0)
    box(x0 - .3, y0 - .3, 0, x1 + .3, y1 + .3, 1.2, MARBLE, bevel=.05)
    for i in range(6):
        box(-3.5 + i * .1, y0 - 3.2 + i * .5, 0, 3.5 - i * .1, y0, .2 * (i + 1) + (.02 if i == 5 else 0), MARBLE)
    box(x0, y0 + 2.2, 1.2, x1, y1, 8.0, MARBLE, bevel=.03)
    # portico columns
    for k in range(6):
        xc = x0 + .7 + k * (x1 - x0 - 1.4) / 5
        cyl(xc, y0 + .6, 1.2, 1.5, .55, MARBLE, verts=16)
        cyl(xc, y0 + .6, 1.5, 7.4, .4, MARBLE, verts=20)
        cyl(xc, y0 + .6, 7.4, 7.7, .55, GOLD, verts=16)
        for f in range(8):  # fluting
            a = f / 8 * math.tau
            beam((xc + math.cos(a) * .4, y0 + .6 + math.sin(a) * .4, 1.6), (xc + math.cos(a) * .4, y0 + .6 + math.sin(a) * .4, 7.3), .05, STONE_L)
    box(x0 - .2, y0 - .1, 7.7, x1 + .2, y1 + .2, 8.5, MARBLE, bevel=.03)
    box(x0 - .25, y0 - .15, 8.0, x1 + .25, y0 + .05, 8.2, GOLD)
    # pediment roof, ridge along y
    tiled_roof_y(x0 - .2, x1 + .2, y0 - .1, y1 + .2, 8.5, 2.6, mat_textured("roof_gold", "tiles", (0.55, 0.38, 0.12), (0.4, 0.27, 0.08), bump=.4))
    gable_tri_y(y0 - .1, x0 - .2, x1 + .2, 8.5, 2.6, MARBLE)
    bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=.75, depth=.2, location=(0, y0 - .2, 9.5), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, GOLD)
    bpy.ops.mesh.primitive_torus_add(major_radius=.6, minor_radius=.07, location=(0, y0 - .32, 9.5), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, mat_basic("gold_dark", (0.5, 0.33, 0.1), rough=.3, metal=1))
    # vault door and windows on the cella
    bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=1.5, depth=.3, location=(0, y0 + 2.1, 3.0), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, mat_basic("vault", (0.55, 0.4, 0.15), rough=.35, metal=1))
    for r_ in (1.1, .6):
        bpy.ops.mesh.primitive_torus_add(major_radius=r_, minor_radius=.06, location=(0, y0 + 1.92, 3.0), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, GOLD)
    for k in range(6):
        a = k / 6 * math.tau
        beam((0, y0 + 1.9, 3.0), (math.cos(a) * 1.0, y0 + 1.9, 3.0 + math.sin(a) * 1.0), .07, GOLD)
    for xc in (-3.5, 3.5):
        window_y(xc, y0 + 2.18, 4.6, 1.0, 2.6, glass=GLASS, frame=GOLD)
    for yc in (y0 + 3.8, y1 - 1.5):
        window_x(x1 + .02, yc, 4.6, 1.0, 2.6, glass=GLASS, frame=GOLD)
    # golden dome behind the pediment
    dome(0, 2.6, 8.5, 3.0, m=GOLD, drum=MARBLE, drum_h=1.6)
    crystal(0, 2.6, 14.8, .45, mat_basic("magic_gold", (1, .8, .3), emit=(1, .75, .3), emit_strength=6), light=120, color=(1, .75, .35))
    # guardian statues (stylised griffins: body + wings) on pedestals
    for sx in (-3.8, 3.8):
        box(sx - .6, y0 - 3.0, 0, sx + .6, y0 - 1.8, 1.6, MARBLE, bevel=.05)
        sphere(sx, y0 - 2.4, 2.2, .55, GOLD, sub=3, scale=(.8, 1.2, .9))
        sphere(sx, y0 - 2.95, 2.75, .32, GOLD, sub=3)
        cyl(sx, y0 - 3.25, 2.7, 2.8, .12, GOLD, verts=6, r2=.0)
        for w in (-1, 1):
            poly([(sx + w * .35, y0 - 2.4, 2.3), (sx + w * 1.0, y0 - 2.1, 3.4), (sx + w * .5, y0 - 1.9, 2.4)], [(0, 1, 2)], GOLD)
    brazier(-2.2, y0 - 3.6, light=70)
    brazier(2.2, y0 - 3.6, light=70)
    for bx in (x0 + .4, x1 - .4):
        wall_banner_y(bx, y0 + 2.18, 7.4, CLOTH_BLUE, w=.6, l=2.4, emblem=GOLD)


# ------------------------------------------------------------------ prison (walled gaol with punishment square)
def prison():
    plot(-9.0, -11.0, 9.5, 8.0, m=mat_textured("cobble_dark", "cobble", (0.2, 0.19, 0.18), (0.12, 0.11, 0.1), bump=.8))
    WX0, WX1, WY0, WY1, WT, WH = -7.5, 7.5, -4.0, 7.0, .7, 3.6
    # cell block
    x0, x1, y0, y1 = -5.0, 5.0, -.5, 5.5
    box(x0 - .3, y0 - .3, 0, x1 + .3, y1 + .3, .8, STONE, bevel=.04)
    box(x0, y0, .8, x1, y1, 11.0, DARKSTONE, bevel=.03)
    for z in (4.55, 7.45):
        box(x0 - .1, y0 - .1, z, x1 + .1, y1 + .1, z + .16, STONE)
    box(x0 - .25, y0 - .25, 11.0, x1 + .25, y1 + .25, 11.35, STONE)
    crenellate(x0 - .1, y0 - .1, x1 + .1, y1 + .1, 11.35, m=DARKSTONE, step=1.0, size=.55, h=.7)
    CELL = mat_basic("cell_dim", (0.2, 0.08, 0.03), rough=.6, emit=(1.0, 0.42, 0.14), emit_strength=.9)
    rnd = random.Random(7)
    def cell_y(xc, zc):
        box(xc - .36, y0 - .05, zc - .55, xc + .36, y0 - .01, zc + .55, CELL if rnd.random() < .3 else GLASS_DARK)
        for k in range(4):
            beam((xc - .27 + k * .18, y0 - .12, zc - .55), (xc - .27 + k * .18, y0 - .12, zc + .55), .05, IRON)
        beam((xc - .36, y0 - .12, zc), (xc + .36, y0 - .12, zc), .05, IRON)
        box(xc - .5, y0 - .22, zc - .7, xc + .5, y0, zc - .55, STONE)
        box(xc - .5, y0 - .12, zc + .55, xc + .5, y0, zc + .68, STONE)
    def cell_x(yc, zc):
        box(x1 + .01, yc - .36, zc - .55, x1 + .05, yc + .36, zc + .55, CELL if rnd.random() < .3 else GLASS_DARK)
        for k in range(4):
            beam((x1 + .12, yc - .27 + k * .18, zc - .55), (x1 + .12, yc - .27 + k * .18, zc + .55), .05, IRON)
        beam((x1 + .12, yc - .36, zc), (x1 + .12, yc + .36, zc), .05, IRON)
        box(x1, yc - .5, zc - .7, x1 + .22, yc + .5, zc - .55, STONE)
        box(x1, yc - .5, zc + .55, x1 + .12, yc + .5, zc + .68, STONE)
    for zc in (3.3, 6.1, 9.0):
        for xc in (-3.6, -1.8, 0, 1.8, 3.6):
            cell_y(xc, zc)
        for yc in (.9, 2.5, 4.1):
            cell_x(yc, zc)
    # guard house and warding crystal on the roof
    box(1.2, 2.4, 11.35, 3.8, 4.8, 13.3, STONE, bevel=.03)
    window_y(2.5, 2.38, 12.4, .6, .8, glass=GLASS_RED, frame=IRON)
    pyramid_roof(1.2, 2.4, 3.8, 4.8, 13.3, 1.8, ROOF_SLATE)
    cyl(-2.6, 2.4, 11.35, 12.3, .35, STONE_L, verts=8)
    crystal(-2.6, 2.4, 12.4, .5, GLASS_RED, light=120, color=(1.0, .25, .1))
    # curtain wall with iron spikes
    def wall_seg(ax0, ay0, ax1, ay1):
        box(ax0, ay0, 0, ax1, ay1, WH, STONE, bevel=.03)
        box(ax0 - .08, ay0 - .08, WH, ax1 + .08, ay1 + .08, WH + .2, STONE_L)
    def spikes(ax0, ay0, ax1, ay1):
        n = int(math.hypot(ax1 - ax0, ay1 - ay0) / .45)
        for k in range(n + 1):
            u = k / n
            cyl(ax0 + (ax1 - ax0) * u, ay0 + (ay1 - ay0) * u, WH + .2, WH + .95, .05, IRON, verts=6, r2=0)
        beam((ax0, ay0, WH + .5), (ax1, ay1, WH + .5), .04, IRON)
    wall_seg(WX0, WY0 - WT, -2.8, WY0)
    wall_seg(2.8, WY0 - WT, WX1, WY0)
    wall_seg(WX1 - WT, WY0 - WT, WX1, WY1)
    wall_seg(WX0, WY0 - WT, WX0 + WT, WY1)
    wall_seg(WX0, WY1 - WT, WX1, WY1)
    spikes(WX0 + 1.3, WY0 - WT / 2, -2.9, WY0 - WT / 2)
    spikes(2.9, WY0 - WT / 2, WX1 - 1.3, WY0 - WT / 2)
    spikes(WX1 - WT / 2, WY0 + .9, WX1 - WT / 2, WY1 - 1.3)
    spikes(WX0 + WT / 2, WY0 + .9, WX0 + WT / 2, WY1 - 1.3)
    spikes(WX0 + 1.3, WY1 - WT / 2, WX1 - 1.3, WY1 - WT / 2)
    # gatehouse with portcullis and shackles emblem
    gy = WY0 - WT
    box(-2.9, gy - .6, 0, -1.8, WY0 + .2, 5.6, STONE, bevel=.03)
    box(1.8, gy - .6, 0, 2.9, WY0 + .2, 5.6, STONE, bevel=.03)
    box(-2.9, gy - .6, 3.9, 2.9, WY0 + .2, 5.6, STONE, bevel=.03)
    crenellate(-2.9, gy - .6, 2.9, WY0 + .2, 5.6, m=STONE, step=.95, size=.5, h=.6)
    box(-1.8, gy - .2, 0, 1.8, WY0 + .2, 3.9, GLASS_DARK)
    bars_y(-1.75, 1.75, gy - .45, 0, 3.85, step=.32, t=.1)
    for k in range(5):
        beam((-1.75, gy - .47, .5 + k * .75), (1.75, gy - .47, .5 + k * .75), .08, IRON)
    box(-1.0, gy - .66, 4.15, 1.0, gy - .6, 5.35, IRON)
    shackles_emblem_y(0, gy - .72, 4.75, s=.75, m=GOLD)
    for sx in (-3.3, 3.3):
        brazier(sx, gy - 1.3, light=80)
    # wanted posters on the wall
    INK = mat_basic("ink", (0.08, 0.06, 0.05), rough=.9)
    for (px, pz) in ((3.8, 1.7), (4.7, 2.0), (5.6, 1.6), (6.4, 1.9)):
        box(px - .3, gy - .03, pz - .4, px + .3, gy, pz + .4, PAPER)
        box(px - .14, gy - .04, pz - .05, px + .14, gy - .03, pz + .28, INK)
        box(px - .2, gy - .04, pz - .3, px + .2, gy - .03, pz - .24, INK)
    # watch towers with lookout huts
    def watchtower(cx, cy):
        box(cx - 1.2, cy - 1.2, 0, cx + 1.2, cy + 1.2, 7.0, STONE, bevel=.03)
        box(cx - .12, cy - 1.22, 4.2, cx + .12, cy - 1.18, 5.2, GLASS_DARK)
        box(cx + 1.18, cy - .12, 4.2, cx + 1.22, cy + .12, 5.2, GLASS_DARK)
        box(cx - 1.45, cy - 1.45, 7.0, cx + 1.45, cy + 1.45, 7.25, WOOD)
        for (px, py) in ((cx - 1.3, cy - 1.3), (cx + 1.3, cy - 1.3), (cx - 1.3, cy + 1.3), (cx + 1.3, cy + 1.3)):
            box(px - .09, py - .09, 7.25, px + .09, py + .09, 9.0, WOOD)
        for (a, b) in (((cx - 1.3, cy - 1.3), (cx + 1.3, cy - 1.3)), ((cx + 1.3, cy - 1.3), (cx + 1.3, cy + 1.3)),
                       ((cx + 1.3, cy + 1.3), (cx - 1.3, cy + 1.3)), ((cx - 1.3, cy + 1.3), (cx - 1.3, cy - 1.3))):
            beam((a[0], a[1], 8.0), (b[0], b[1], 8.0), .08, WOOD)
        pyramid_roof(cx - 1.3, cy - 1.3, cx + 1.3, cy + 1.3, 9.0, 1.9, ROOF_SLATE)
        sphere(cx, cy, 7.6, .25, FLAME, sub=2, scale=(1, 1, 1.4))
        cyl(cx, cy, 7.25, 7.45, .3, IRON, verts=10, r2=.4)
        point_light(cx, cy, 7.9, 90, (1.0, .5, .18), .2)
    watchtower(WX0 + .4, WY0 - .2)
    watchtower(WX1 - .4, WY0 - .2)
    watchtower(WX1 - .4, WY1 - .4)
    # punishment square: pillory, gibbet cage, ball and chain
    pillory(-4.6, -7.6)
    gx, gyy = 3.4, -9.2
    box(gx - .5, gyy - .5, 0, gx + .5, gyy + .5, .5, STONE_L, bevel=.03)
    box(gx - .15, gyy - .15, .5, gx + .15, gyy + .15, 5.6, WOOD)
    beam((gx, gyy, 5.45), (gx + 2.1, gyy, 5.45), .2, WOOD)
    beam((gx, gyy, 4.3), (gx + 1.0, gyy, 5.4), .12, WOOD)
    chain((gx + 1.95, gyy, 5.3), (gx + 1.95, gyy, 4.15), links=6, sag=0)
    cx_, cy_ = gx + 1.95, gyy
    for zr in (1.9, 3.05, 3.95):
        bpy.ops.mesh.primitive_torus_add(major_radius=.55, minor_radius=.04, location=(cx_, cy_, zr))
        link(bpy.context.object, IRON)
    for k in range(12):
        a = k / 12 * math.tau
        beam((cx_ + math.cos(a) * .55, cy_ + math.sin(a) * .55, 1.9), (cx_ + math.cos(a) * .55, cy_ + math.sin(a) * .55, 3.95), .04, IRON)
    sphere(cx_, cy_, 3.95, .56, IRON, sub=2, scale=(1, 1, .45))
    sphere(-1.6, -8.9, .3, .3, IRON, sub=3)
    chain((-1.6, -8.6, .3), (-2.9, -7.6, .12), links=8, sag=-.05)
    bpy.ops.mesh.primitive_torus_add(major_radius=.16, minor_radius=.05, location=(-3.0, -7.55, .08))
    link(bpy.context.object, IRON)
    for (bx, by) in ((-7.8, -9.6), (7.9, -10.0)):
        brazier(bx, by, light=60)


# ------------------------------------------------------------------ city gate
def city_gate():
    plot(-9.0, -6.5, 9.0, 4.5)
    # road through the gate
    box(-2.0, -6.5, 0, 2.0, 4.5, .1, mat_textured("cobble_road", "cobble", (0.36, 0.31, 0.26), (0.22, 0.19, 0.16), bump=.8))
    gx0, gx1, gy0, gy1 = -3.2, 3.2, -2.5, 2.5
    box(gx0, gy0, 0, gx1, gy1, 9.5, STONE, bevel=.04)
    arch_opening(0, gy0, 0.1, 3.4, 5.2, m=STONE_L, inner=GLASS_DARK)
    for k in range(7):  # raised portcullis
        beam((-1.5 + k * .5, gy0 - .15, 4.0), (-1.5 + k * .5, gy0 - .15, 5.6), .1, IRON)
        cyl(-1.5 + k * .5, gy0 - .15, 3.7, 4.0, .06, IRON, verts=6, r2=0)
    for k in range(3):
        beam((-1.7, gy0 - .15, 4.2 + k * .55), (1.7, gy0 - .15, 4.2 + k * .55), .1, IRON)
    window_y(-1.6, gy0 - .02, 7.4, .5, 1.0, glass=GLASS, frame=STONE_L)
    window_y(1.6, gy0 - .02, 7.4, .5, 1.0, glass=GLASS, frame=STONE_L)
    box(gx0 - .2, gy0 - .3, 9.5, gx1 + .2, gy1 + .2, 9.9, STONE_L)
    crenellate(gx0 - .1, gy0 - .2, gx1 + .1, gy1 + .1, 9.9, step=1.0)
    # machicolations
    for k in range(7):
        box(gx0 + .3 + k * .95, gy0 - .55, 8.7, gx0 + .6 + k * .95, gy0 - .2, 9.5, STONE_L)
    # flanking towers
    for cx in (-4.6, 4.6):
        round_tower(cx, -1.2, 2.2, 12.5, wall=STONE, roof=ROOF_SLATE, cone=5.0, crenel=False, nwin=3, pennant=CLOTH)
        crystal(cx, -1.2, 19.4, .4, MAGIC, light=120)
    # wall stubs
    box(-9.0, -1.0, 0, -6.4, 1.2, 7.0, STONE, bevel=.03)
    crenellate(-9.0, -1.0, -6.4, 1.2, 7.0, step=1.0)
    box(6.4, -1.0, 0, 9.0, 1.2, 7.0, STONE, bevel=.03)
    crenellate(6.4, -1.0, 9.0, 1.2, 7.0, step=1.0)
    wall_banner_y(-2.4, gy0 - .02, 9.2, CLOTH, w=.8, l=3.2, emblem=GOLD)
    wall_banner_y(2.4, gy0 - .02, 9.2, CLOTH, w=.8, l=3.2, emblem=GOLD)
    torch(-2.2, gy0 - .3, 3.6)
    torch(2.2, gy0 - .3, 3.6)
    # guard post props
    barrel(-3.6, -4.5)
    crate(-4.4, -4.8, .6, .2)
    for k in range(3):  # spear rack
        beam((3.3 + k * .3, -4.4, 0), (3.4 + k * .3, -4.2, 2.2), .05, WOOD)
        cyl(3.4 + k * .3, -4.2, 2.2, 2.5, .06, IRON, verts=6, r2=0)


# ------------------------------------------------------------------ arena
def arena():
    plot(-12.8, -12.0, 12.8, 10.0, m=SAND)
    A = .78
    box(-6.5, -5.0, 0, 6.5, 5.0, .12, SAND)  # fighting floor
    ellipse_ring(0, 0, 6.6, 7.3, 0, 1.4, STONE_L, A)  # podium wall
    for k, (ri, ro, z1) in enumerate(((7.3, 8.3, 2.2), (8.3, 9.2, 3.0), (9.2, 10.1, 3.8), (10.1, 10.9, 4.6))):
        ellipse_ring(0, 0, ri, ro, 0, z1, WOOD if k % 2 else STONE, A)
    ellipse_ring(0, 0, 10.9, 11.8, 0, 7.5, STONE_L, A)  # outer wall
    ellipse_ring(0, 0, 10.85, 11.9, 7.5, 7.9, STONE, A)
    # arcades on the outer wall, two tiers
    n = 28
    for i in range(n):
        a = i / n * math.tau
        if math.sin(a) > .35 and abs(math.cos(a)) < .5:
            continue
        x, y = math.cos(a) * 11.82, math.sin(a) * 11.82 * A
        nrm = math.atan2(math.sin(a) / A, math.cos(a))
        for (zb, h) in ((.3, 3.0), (3.9, 2.6)):
            o = box(-.55, -.05, zb, .55, .05, zb + h - .55, GLASS_DARK if zb < 1 else GLASS)
            o.location = (x, y, 0)
            o.rotation_euler = (0, 0, nrm + math.pi / 2)
            bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.55, depth=.1, location=(x, y, zb + h - .55), rotation=(math.pi / 2, 0, nrm + math.pi / 2))
            link(bpy.context.object, GLASS_DARK if zb < 1 else GLASS)
        # pilaster
        b2 = box(-.18, -.12, 0, .18, .12, 7.5, STONE, bevel=.02)
        a2 = a + math.pi / n
        b2.location = (math.cos(a2) * 11.85, math.sin(a2) * 11.85 * A, 0)
        b2.rotation_euler = (0, 0, math.atan2(math.sin(a2) / A, math.cos(a2)) + math.pi / 2)
    # banner poles around the rim
    for i in range(12):
        a = i / 12 * math.tau
        x, y = math.cos(a) * 11.35, math.sin(a) * 11.35 * A
        cyl(x, y, 7.9, 11.0, .07, WOOD, verts=8)
        sphere(x, y, 11.05, .13, GOLD)
        cl = CLOTH if i % 2 else CLOTH_GOLD
        poly([(x, y, 10.8), (x + .9, y - .2, 10.5), (x + .9, y - .2, 9.3), (x, y, 9.0)], [(0, 1, 2, 3)], cl)
    # main gate on the front (-y side)
    gy = -11.8 * A
    box(-2.6, gy - 1.6, 0, 2.6, gy + 1.2, 10.0, STONE_L, bevel=.04)
    arch_opening(0, gy - 1.6, 0, 2.6, 4.5, m=STONE, inner=GLASS_DARK)
    crenellate(-2.7, gy - 1.7, 2.7, gy + 1.3, 10.0, step=.9, size=.45)
    wall_banner_y(-1.7, gy - 1.62, 9.4, CLOTH, w=.7, l=3.0, emblem=GOLD)
    wall_banner_y(1.7, gy - 1.62, 9.4, CLOTH, w=.7, l=3.0, emblem=GOLD)
    for sx in (-3.2, 3.2):
        brazier(sx, gy - 2.6, light=90)
    # crossed-swords emblem over the gate
    for s in (-1, 1):
        beam((-1.0 * s, gy - 1.7, 5.4), (1.0 * s, gy - 1.7, 7.4), .12, IRON)
    sphere(0, gy - 1.75, 6.4, .45, GOLD, sub=3, scale=(1, .3, 1))
    # weapon racks and a training dummy in the ring
    for k in range(4):
        beam((-4.0 + k * .3, 2.8, 0), (-3.9 + k * .3, 3.0, 2.0), .05, WOOD)
    cyl(3.0, -1.0, 0, 1.6, .1, WOOD, verts=8)
    beam((2.4, -1.0, 1.2), (3.6, -1.0, 1.2), .1, WOOD)
    sphere(3.0, -1.0, 1.8, .25, mat_basic("sack", (0.5, 0.4, 0.25), rough=.9), sub=2)
    torch(-6.8, 0, 2.0)
    torch(6.8, 0, 2.0)


# ------------------------------------------------------------------ centre (cloister / almshouse)
def centre():
    plot(-9.5, -8.0, 9.5, 8.5)
    TEAL = CLOTH_GREEN
    # back wing (along x) and side wings (along y), courtyard open to the front
    def wing_x(x0, x1, y0, y1):
        box(x0, y0, 0, x1, y1, 3.4, STONE, bevel=.03)
        box(x0, y0, 3.4, x1, y1, 6.0, PLASTER, bevel=.02)
        timber_face_y(x0, x1, y0, 3.4, 6.0, spacing=1.4)
        timber_face_x(x1, y0, y1, 3.4, 6.0, spacing=1.4)
        tiled_roof_x(x0, x1, y0, y1, 6.0, 2.6, ROOF_RED)
        gable_tri_x(x1, y0, y1, 6.0, 2.6, PLASTER)
        gable_tri_x(x0, y0, y1, 6.0, 2.6, PLASTER)
        for k in range(int((x1 - x0) / 1.4)):
            xc = x0 + .7 + k * 1.4
            if k % 2:
                window_y(xc, y0 - .06, 4.7, .55, .9)
    def wing_y(x0, x1, y0, y1):
        box(x0, y0, 0, x1, y1, 3.4, STONE, bevel=.03)
        box(x0, y0, 3.4, x1, y1, 6.0, PLASTER, bevel=.02)
        timber_face_x(x1, y0, y1, 3.4, 6.0, spacing=1.4)
        timber_face_y(x0, x1, y0, 3.4, 6.0, spacing=1.4)
        tiled_roof_y(x0, x1, y0, y1, 6.0, 2.4, ROOF_RED)
        gable_tri_y(y0, x0, x1, 6.0, 2.4, PLASTER)
        for k in range(int((y1 - y0) / 1.4)):
            yc = y0 + .7 + k * 1.4
            if k % 2:
                window_x(x1 + .06, yc, 4.7, .55, .9)
        window_y((x0 + x1) / 2, y0 - .06, 7.0, .5, .7)
    wing_x(-8.0, 8.0, 3.0, 7.0)
    wing_y(-8.0, -4.5, -5.5, 3.0)
    wing_y(4.5, 8.0, -5.5, 3.0)
    # arcade on the back wing facing the courtyard
    for k in range(5):
        arch_opening(-3.2 + k * 1.6, 3.0, .0, 1.1, 2.6, inner=GLASS)
    for k in range(4):
        arch_opening(-4.0 + k * 2.4, 8.0, 0, 1.0, 2.2, inner=GLASS, axis="x", face=1) if False else None
    for k in range(5):
        arch_opening(-4.3 + k * 1.7, 8.0, .0, 1.1, 2.6, inner=GLASS, axis="x", face=1)
    # bell tower on the back wing
    box(-1.3, 3.6, 6.0, 1.3, 6.2, 11.0, STONE_L, bevel=.03)
    for (a, b) in ((-1.3, 3.6), (1.3, 3.6), (1.3, 6.2), (-1.3, 6.2)):
        box(a - .02, b - .02, 11.0, a + .4 * (1 if a < 0 else -1), b + .4 * (1 if b < 5 else -1), 13.0, STONE_L)
    cyl(0, 4.9, 11.4, 12.4, .55, GOLD, verts=20, r2=.25)
    pyramid_roof(-1.3, 3.6, 1.3, 6.2, 13.0, 3.6, ROOF_RED)
    # courtyard: fountain, garden beds, benches, a tree
    fountain(0, -1.0, 1.6)
    for (bx, by) in ((-3.3, -4.5), (2.0, -4.5), (-3.3, 1.0), (2.0, 1.0)):
        box(bx, by, 0, bx + 1.3, by + 1.2, .3, WOOD)
        for i in range(3):
            for j in range(3):
                sphere(bx + .25 + i * .4, by + .25 + j * .35, .45, .16, LEAF if (i + j) % 2 else LEAF2, sub=1)
                if (i + j) % 3 == 0:
                    sphere(bx + .25 + i * .4, by + .25 + j * .35, .6, .07, FLOWER2, sub=1)
    for (bx, by, r) in ((-2.6, -2.6, 0), (2.6, -2.6, 0)):
        box(bx - .7, by - .2, .4, bx + .7, by + .2, .5, WOOD)
        for s in (-1, 1):
            box(bx + s * .6 - .05, by - .2, 0, bx + s * .6 + .05, by + .2, .4, WOOD)
    tree(-6.2, -6.8, 5.5, 1.8, LEAF)
    for bx_ in (-6.25, 6.25):
        wall_banner_y(bx_, -5.56, 5.7, TEAL, w=.6, l=2.2, emblem=GOLD)
    lantern(-4.4, -5.4, 2.4, (1, 0), light=40)
    lantern(4.4, -5.4, 2.4, (-1, 0), light=40)


# ------------------------------------------------------------------ farm
def farm():
    plot(-12.0, -10.0, 12.0, 9.0, m=GRASS)
    PLANK = mat_textured("plank", "wood", (0.32, 0.12, 0.07), (0.2, 0.07, 0.04), scale=1.5, bump=.3)
    # barn
    bx0, bx1, by0, by1 = -9.0, -1.0, -1.0, 6.5
    box(bx0 - .1, by0 - .1, 0, bx1 + .1, by1 + .1, .5, STONE_L)
    box(bx0, by0, .5, bx1, by1, 5.0, PLANK)
    for k in range(int((bx1 - bx0) / .4) + 1):
        beam((bx0 + k * .4, by0 - .04, .5), (bx0 + k * .4, by0 - .04, 5.0), .05, TIMBER)
    tiled_roof_y(bx0, bx1, by0, by1, 5.0, 3.8, ROOF_RED, overhang=.6)
    gable_tri_y(by0, bx0, bx1, 5.0, 3.8, PLANK)
    box(-6.6, by0 - .08, .5, -3.4, by0 - .02, 4.0, WOOD)
    for s in (-1, 1):
        beam((-5.0 + s * 1.6, by0 - .12, .5), (-5.0 - s * 1.6, by0 - .12, 4.0), .1, mat_basic("white_trim", (.8, .78, .72)))
    box(-6.6, by0 - .14, 3.95, -3.4, by0 - .06, 4.1, mat_basic("white_trim", (.8, .78, .72)))
    window_y(-5.0, by0 - .02, 6.6, .9, .9, glass=GLASS)
    for k in range(3):
        window_x(bx1 + .02, by0 + 1.5 + k * 2.4, 2.8, .7, .9, glass=GLASS if k != 1 else GLASS_DARK, shutters=True)
    # windmill
    mx, my = 6.0, 3.5
    cyl(mx, my, 0, 9.5, 2.3, STONE_L, verts=32, r2=1.5)
    for zc in (3.0, 6.5):
        window_y(mx, my - 2.0 + (zc - 3) * .1, zc, .5, .8, glass=GLASS)
    arch_opening(mx - .0, my - 2.25, 0, 1.0, 2.0, m=STONE, inner=WOOD)
    cyl(mx, my, 9.5, 12.0, 1.8, ROOF_SLATE, verts=32, r2=.3)
    hub = (mx + 1.2, my - 1.2, 10.2)
    sphere(*hub, .35, WOOD)
    SAIL = mat_basic("sail", (0.78, 0.72, 0.6), rough=.9)
    d = Vector((1, -1, 0)).normalized()
    up = Vector((0, 0, 1))
    side = d.cross(up).normalized()
    for k in range(4):
        a = k * math.pi / 2 + math.radians(20)
        v = up * math.cos(a) + side * math.sin(a)
        p0 = Vector(hub)
        p1 = p0 + v * 7.0
        beam(tuple(p0), tuple(p1), .14, WOOD)
        perp = d.cross(v).normalized()
        q0, q1 = p0 + v * 1.2, p0 + v * 6.8
        poly([tuple(q0), tuple(q1), tuple(q1 + perp * 1.3), tuple(q0 + perp * 1.3)], [(0, 1, 2, 3)], SAIL)
        for t in range(6):
            pa = p0 + v * (1.2 + t * 1.12)
            beam(tuple(pa), tuple(pa + perp * 1.3), .05, WOOD)
    # crop field with fence
    fx0, fx1, fy0, fy1 = -10.5, 10.5, -9.0, -3.0
    box(fx0, fy0, 0, fx1, fy1, .1, DIRT)
    WHEAT = mat_textured("wheat", "wood", (0.7, 0.55, 0.18), (0.5, 0.38, 0.1), scale=8, bump=.5)
    CABBAGE = LEAF2
    for k in range(14):
        y = fy0 + .4 + k * .42
        m = WHEAT if k < 7 else CABBAGE
        box(fx0 + .4, y - .14, .1, fx1 - .4, y + .14, .55 if k < 7 else .35, m, bevel=.08)
    for k in range(int((fx1 - fx0) / 1.5) + 1):
        x = fx0 + k * 1.5
        beam((x, fy1 + .3, 0), (x, fy1 + .3, 1.0), .1, WOOD)
        beam((x, fy0 - .3, 0), (x, fy0 - .3, 1.0), .1, WOOD)
    for y in (fy1 + .3, fy0 - .3):
        beam((fx0, y, .8), (fx1, y, .8), .07, WOOD)
        beam((fx0, y, .45), (fx1, y, .45), .07, WOOD)
    # scarecrow
    beam((2.0, -6.0, 0), (2.0, -6.0, 2.4), .08, WOOD)
    beam((1.3, -6.0, 1.8), (2.7, -6.0, 1.8), .07, WOOD)
    sphere(2.0, -6.0, 2.55, .22, mat_basic("sack", (0.5, 0.4, 0.25), rough=.9), sub=2)
    cyl(2.0, -6.0, 2.7, 3.0, .35, WHEAT, verts=12, r2=.05)
    # hay bales, cart, trough, chickens coop
    for (hx, hy) in ((0.5, 0.0), (1.6, 0.4), (1.0, 1.4)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=.55, depth=1.0, location=(hx, hy, .55), rotation=(0, math.pi / 2, .4))
        link(bpy.context.object, WHEAT)
    box(-0.3, 3.0, .5, 2.2, 4.4, .8, WOOD)
    for k in (0, 1):
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.5, depth=.1, location=(1.0, 2.95 + k * 1.5, .5), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, WOOD)
    box(8.5, -1.5, 0, 10.5, -.9, .6, WOOD)
    box(8.6, -1.4, .5, 10.4, -1.0, .58, mat_basic("water3", (0.08, 0.15, 0.2), rough=.05))
    tree(10.0, 7.0, 6.0, 2.1, LEAF2)
    tree(-11.0, -1.5, 5.0, 1.7, LEAF)
    lantern(bx1 + .5, by0 + .2, 2.6, (-1, 0), light=40)


# ------------------------------------------------------------------ player's house (manor)
def player_house():
    x0, x1, y0, y1 = -5.5, 5.5, -3.5, 3.5
    plot(x0 - 2.5, y0 - 6.0, x1 + 4.0, y1 + 1.5, m=GRASS)
    box(-1.4, y0 - 6.0, 0, 1.4, y0, .1, COBBLE)
    box(x0 - .2, y0 - .2, 0, x1 + .2, y1 + .2, .6, STONE_L, bevel=.04)
    box(x0, y0, .6, x1, y1, 4.0, STONE_L, bevel=.03)
    box(x0 - .1, y0 - .1, 4.0, x1 + .1, y1 + .1, 4.3, GOLD)
    box(x0, y0, 4.3, x1, y1, 7.4, PLASTER, bevel=.02)
    timber_face_y(x0, x1, y0, 4.3, 7.4, spacing=1.37)
    timber_face_x(x1, y0, y1, 4.3, 7.4, spacing=1.4)
    for k in range(4):
        xc = x0 + 1.4 + k * 2.75
        if abs(xc) > 1.2:
            window_y(xc, y0 - .02, 2.3, .9, 1.6, glass=GLASS, frame=STONE, shutters=False)
    for k in range(4):
        xc = x0 + 2.05 + k * 2.74
        window_y(xc, y0 - .08, 5.9, .65, 1.1, glass=GLASS, box_flowers=True)
    for k in range(3):
        yc = y0 + 1.2 + k * 2.3
        window_x(x1 + .02, yc, 2.3, .9, 1.6, glass=GLASS, frame=STONE)
        window_x(x1 + .08, yc, 5.9, .65, 1.1, glass=GLASS)
    tiled_roof_x(x0, x1, y0, y1, 7.4, 3.8, ROOF_SLATE)
    gable_tri_x(x1, y0, y1, 7.4, 3.8, PLASTER)
    gable_tri_x(x0, y0, y1, 7.4, 3.8, PLASTER)
    window_x(x1 + .06, 0, 8.6, .6, .8)
    for k in range(5):  # gold ridge finials
        cyl(x0 + k * (x1 - x0) / 4, 0, 11.2, 11.9, .05, GOLD, verts=8)
        sphere(x0 + k * (x1 - x0) / 4, 0, 11.9, .12, GOLD)
    for cx in (-2.5, 2.5):
        box(cx - .4, 1.0, 9.0, cx + .4, 1.8, 12.0, STONE, bevel=.02)
    # porch with columns and balcony
    box(-2.0, y0 - 1.8, .6, 2.0, y0, .75, STONE_L)
    for sx in (-1.7, 1.7):
        cyl(sx, y0 - 1.5, .75, 4.0, .2, MARBLE, verts=16)
    box(-2.1, y0 - 1.9, 4.0, 2.1, y0, 4.3, STONE_L)
    for k in range(10):
        beam((-1.9 + k * .42, y0 - 1.75, 4.3), (-1.9 + k * .42, y0 - 1.75, 5.1), .05, GOLD)
    beam((-2.0, y0 - 1.75, 5.1), (2.0, y0 - 1.75, 5.1), .08, GOLD)
    arch_opening(0, y0, .75, 1.6, 2.8, m=STONE, inner=WOOD)
    for i in range(3):
        box(-1.6 + i * .1, y0 - 2.6 + i * .3, 0, 1.6 - i * .1, y0 - 1.8, .2 * (i + 1), STONE_L)
    lantern(-1.2, y0 - .3, 2.6, (0, -1), light=50)
    lantern(1.2, y0 - .3, 2.6, (0, -1), light=50)
    # tower with balcony ring and spire
    tx, ty = x0 - .6, y0 + .4
    top = round_tower(tx, ty, 1.7, 13.0, wall=STONE_L, roof=None, nwin=3)
    cyl(tx, ty, 10.0, 10.25, 2.3, STONE, verts=32)
    for k in range(20):
        a = k / 20 * math.tau
        beam((tx + math.cos(a) * 2.2, ty + math.sin(a) * 2.2, 10.25), (tx + math.cos(a) * 2.2, ty + math.sin(a) * 2.2, 11.0), .05, GOLD)
    bpy.ops.mesh.primitive_torus_add(major_radius=2.2, minor_radius=.05, location=(tx, ty, 11.0))
    link(bpy.context.object, GOLD)
    cyl(tx, ty, top, top + 6.0, 2.1, ROOF_SLATE, verts=32, r2=.03)
    cyl(tx, ty, top + 5.8, top + 6.8, .05, GOLD, verts=8)
    sphere(tx, ty, top + 6.3, .16, GOLD)
    poly([(tx, ty, top + 6.8), (tx + 1.5, ty - .3, top + 6.55), (tx, ty, top + 6.25)], [(0, 1, 2)], CLOTH_GOLD)
    # garden: hedges, fountain, rose bushes, gate
    hedge(x0 - 2.0, y0 - 5.6, -1.6, y0 - 5.0)
    hedge(1.6, y0 - 5.6, x1 + 3.5, y0 - 5.0)
    hedge(x1 + 3.0, y0 - 5.6, x1 + 3.6, y1 + 1.0)
    fountain(x1 + 1.5, y0 - 2.8, 1.2)
    for (bx, by) in ((x0 + .5, y0 - 1.0), (x0 + 2.0, y0 - 1.0), (3.2, y0 - 1.0), (4.6, y0 - 1.0)):
        sphere(bx, by, .4, .45, LEAF, sub=2)
        for k in range(3):
            sphere(bx + random.uniform(-.3, .3), by - .25, .55 + random.uniform(0, .2), .1, FLOWER, sub=1)
    for sx in (-1.6, 1.6):
        box(sx - .3, y0 - 5.9, 0, sx + .3, y0 - 5.3, 1.6, STONE_L, bevel=.03)
        sphere(sx, y0 - 5.6, 1.8, .25, GOLD)
    for k in range(8):
        beam((-1.3 + k * .37, y0 - 5.6, 0), (-1.3 + k * .37, y0 - 5.6, 1.4 + .25 * math.sin(k / 7 * math.pi)), .05, IRON)
    tree(x1 + 2.5, y1 + .3, 6.0, 2.0, LEAF2)


# ------------------------------------------------------------------ slave market (auction yard with cages)
def slave_market():
    plot(-9.5, -9.5, 9.5, 8.5)
    # enclosure walls at the back and left
    box(-9.3, 7.5, 0, 9.3, 8.3, 3.2, STONE, bevel=.03)
    box(-9.35, 7.45, 3.2, 9.35, 8.35, 3.4, STONE_L)
    box(-9.3, -3.0, 0, -8.5, 8.3, 3.2, STONE, bevel=.03)
    box(-9.35, -3.05, 3.2, -8.45, 8.35, 3.4, STONE_L)
    # slaver's office in the back-left corner, sign with shackles
    house(-8.3, 3.3, 5.2, 4.0, 1, PLASTER_B, ROOF_RED, rise=2.8, jetty=.3, seed=21)
    beam((-3.0, 2.9, 4.0), (-1.6, 2.9, 4.0), .08, IRON)
    box(-2.6, 2.86, 2.9, -1.6, 2.94, 3.9, WOOD, bevel=.02)
    shackles_emblem_y(-2.1, 2.84, 3.4, s=.5, m=GOLD)
    # round auction block with steps, slave post and chains
    ax, ay = -1.2, .2
    cyl(ax, ay, 0, 1.1, 2.6, STONE_L, verts=48)
    cyl(ax, ay, 1.1, 1.22, 2.72, MARBLE, verts=48)
    for i in range(3):
        box(ax - 1.1, ay - 3.75 + i * .4, 0, ax + 1.1, ay - 2.0, .37 * (i + 1), STONE_L)
    box(ax - .16, ay - .16, 1.22, ax + .16, ay + .16, 3.8, WOOD)
    sphere(ax, ay, 3.9, .18, GOLD)
    for zr in (2.0, 3.2):
        bpy.ops.mesh.primitive_torus_add(major_radius=.24, minor_radius=.05, location=(ax, ay, zr))
        link(bpy.context.object, IRON)
    for k in range(3):
        a = -math.pi / 2 + (k - 1) * 1.0
        rx, ry = ax + math.cos(a) * 1.9, ay + math.sin(a) * 1.9
        bpy.ops.mesh.primitive_torus_add(major_radius=.14, minor_radius=.045, location=(rx, ry, 1.26))
        link(bpy.context.object, IRON)
        chain((ax + math.cos(a) * .2, ay + math.sin(a) * .2, 2.0), (rx, ry, 1.3), links=9, sag=.2)
    # auctioneer's lectern and gong
    box(ax + 1.4, ay - 1.3, 1.22, ax + 2.0, ay - .7, 2.3, WOOD, bevel=.03)
    box(ax + 1.32, ay - 1.38, 2.3, ax + 2.08, ay - .62, 2.42, GOLD)
    for s in (-1, 1):
        beam((ax + 1.9 + s * .7, ay + 1.2, 1.22), (ax + 1.9 + s * .7, ay + 1.2, 3.5), .1, TIMBER)
    beam((ax + 1.1, ay + 1.2, 3.5), (ax + 2.7, ay + 1.2, 3.5), .1, TIMBER)
    bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=.55, depth=.06, location=(ax + 1.9, ay + 1.2, 2.65), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, GOLD)
    # draped backdrop with valance and sign
    for s in (-1, 1):
        cyl(ax + s * 2.5, ay + 2.6, 0, 5.4, .14, TIMBER, verts=10)
        sphere(ax + s * 2.5, ay + 2.6, 5.5, .2, GOLD)
    for k in range(20):
        cyl(ax - 2.35 + k * .247, ay + 2.6, 1.22, 4.7, .14, CLOTH, verts=8)
    box(ax - 2.6, ay + 2.4, 4.6, ax + 2.6, ay + 2.8, 5.1, CLOTH_PURPLE)
    for k in range(10):
        sphere(ax - 2.35 + k * .52, ay + 2.38, 4.6, .22, CLOTH_GOLD, sub=2, scale=(1.1, .3, .7))
    box(ax - 1.4, ay + 2.45, 5.1, ax + 1.4, ay + 2.6, 6.3, WOOD, bevel=.03)
    box(ax - 1.5, ay + 2.4, 6.25, ax + 1.5, ay + 2.62, 6.4, GOLD)
    shackles_emblem_y(ax, ay + 2.42, 5.7, s=.55, m=GOLD)
    # row of iron cages on the right
    for cyy in (4.7, 2.0, -.7):
        cage(5.6, cyy, 7.9, cyy + 2.0, h=2.0)
    # cage wagon at the front right
    cage(4.0, -7.4, 7.2, -5.6, h=1.8, wheels=True)
    # bidders' benches behind a chain barrier
    for row in range(2):
        for side in (-1, 1):
            bx, by = -1.2 + side * 2.6, -6.0 - row * 1.4
            box(bx - 1.9, by - .2, .42, bx + 1.9, by + .2, .52, WOOD)
            for s in (-1, 1):
                box(bx + s * 1.7 - .06, by - .2, 0, bx + s * 1.7 + .06, by + .2, .42, WOOD)
    posts = [(-6.2 + k * 2.0, -4.3) for k in range(6)]
    for (px, py) in posts:
        cyl(px, py, 0, 1.1, .08, IRON, verts=8)
        sphere(px, py, 1.15, .11, GOLD)
    for (p, q) in zip(posts, posts[1:]):
        chain((p[0] + .1, p[1], .98), (q[0] - .1, q[1], .98), links=11, sag=.25, r=.06)
    # price board
    bx, by = -6.6, -1.6
    for s in (-1, 1):
        box(bx + s * 1.05 - .06, by - .06, 0, bx + s * 1.05 + .06, by + .06, 2.9, WOOD)
    box(bx - 1.1, by - .1, 1.0, bx + 1.1, by - .02, 2.6, mat_basic("slate_board", (0.06, 0.08, 0.07), rough=.8))
    box(bx - 1.15, by - .12, 2.6, bx + 1.15, by, 2.72, WOOD)
    for k in range(5):
        box(bx - .9, by - .12, 2.3 - k * .27, bx - .9 + random.Random(k).uniform(.6, 1.6), by - .1, 2.35 - k * .27, CHALK)
    brazier(-4.6, -3.2, light=70)
    brazier(2.5, -3.2, light=70)
    banner_pole(-8.8, -8.8, 6.0, CLOTH)


# ------------------------------------------------------------------ movie studio (sound stage with camera crane)
def studio():
    plot(-9.5, -9.5, 9.0, 7.5)
    x0, x1, y0, y1 = -6.0, 3.0, -1.0, 6.5
    WALL = PLASTER_B
    H = 8.0
    xc = (x0 + x1) / 2
    box(x0 - .15, y0 - .15, 0, x1 + .15, y1 + .15, .5, STONE_L, bevel=.03)
    # hollow hall: front wall around a big doorway, sides, back
    dx0, dx1, dh = xc - 2.6, xc + 2.6, 5.6
    box(x0, y0, .5, dx0, y0 + .4, H, WALL, bevel=.02)
    box(dx1, y0, .5, x1, y0 + .4, H, WALL, bevel=.02)
    box(dx0, y0, dh, dx1, y0 + .4, H, WALL, bevel=.02)
    box(x0, y0, .5, x0 + .4, y1, H, WALL)
    box(x1 - .4, y0, .5, x1, y1, H, WALL, bevel=.02)
    box(x0, y1 - .4, .5, x1, y1, H, WALL)
    for xq in (x0, x1):
        box(xq - .3, y0 - .3, 0, xq + .3, y0 + .3, H + .2, STONE_L, bevel=.03)
    box(dx0 - .25, y0 - .2, dh, dx1 + .25, y0 + .05, dh + .4, STONE_L, bevel=.03)
    tiled_roof_y(x0 - .1, x1 + .1, y0 - .2, y1 + .2, H, 3.4, mat_textured("roof_violet", "tiles", (0.22, 0.12, 0.3), (0.14, 0.07, 0.2), bump=.4))
    gable_tri_y(y0 - .05, x0 - .1, x1 + .1, H, 3.4, WALL)
    # sliding hangar doors pushed aside
    for (a, b) in ((dx0 - 2.4, dx0 + .1), (dx1 - .1, dx1 + 2.4)):
        box(a, y0 - .35, .5, b, y0 - .15, dh - .1, WOOD, bevel=.02)
        beam((a + .1, y0 - .38, .7), (b - .1, y0 - .38, dh - .3), .08, IRON)
        beam((a + .1, y0 - .38, dh - .3), (b - .1, y0 - .38, .7), .08, IRON)
    beam((dx0 - 2.6, y0 - .3, dh + .05), (dx1 + 2.6, y0 - .3, dh + .05), .12, IRON)
    # the lit film set inside: canopy bed, drapes, backdrop
    box(x0 + .4, y0 + .4, .5, x1 - .4, y1 - .4, .55, WOOD)
    SET = mat_basic("set_backdrop", (0.5, 0.15, 0.25), rough=.8, emit=(1.0, 0.35, 0.45), emit_strength=1.2)
    box(xc - 3.5, 3.6, .55, xc + 3.5, 3.7, 6.5, SET)
    bed(xc - 1.2, 1.4, xc + 1.2, 3.5, blanket=CLOTH, z=.55)
    for (px, py) in ((xc - 1.25, 1.35), (xc + 1.25, 1.35), (xc - 1.25, 3.5), (xc + 1.25, 3.5)):
        cyl(px, py, .55, 3.4, .05, GOLD, verts=8)
    box(xc - 1.3, 1.3, 3.4, xc + 1.3, 3.55, 3.5, CLOTH_PINK)
    for s in (-1, 1):
        for k in range(4):
            cyl(xc + s * (2.0 + k * .25), 3.4, .55, 5.6, .13, CLOTH_PURPLE, verts=8)
    point_light(xc, 0.6, 4.5, 450, (1.0, 0.75, 0.6), 1.0)
    point_light(xc, 2.8, 5.5, 200, (1.0, 0.4, 0.55), 1.0)
    # film reel emblem on the gable and a giant clapperboard on the ridge
    film_reel_y(xc, y0 - .06, 9.0, r=1.15)
    clapperboard(xc - 1.2, y0 + .4, H + 3.2, s=1.0)
    for s in (-1, 1):
        beam((xc + s * .8, y0 + .35, H + 2.2), (xc + s * .8, y0 + .35, H + 3.3), .12, IRON)
    # film strip along the side wall, buttresses below
    film_strip_x(x1, y0 + .5, y1 - .5, 6.0, h=1.4)
    for yb in (y0 + 1.6, y0 + 4.0, y0 + 6.4):
        box(x1, yb - .3, 0, x1 + .5, yb + .3, 4.9, STONE_L, bevel=.03)
    # dressing-room annex with a gold star on the door
    house(x1 + .2, 2.2, 4.6, 4.0, 1, PLASTER_ROSE, ROOF_RED, rise=2.6, jetty=.3, seed=17)
    STAR = CLOTH_GOLD
    sx, sz, R, r = x1 + 1.6, 3.9, .55, .23
    pts = [(sx + (R if k % 2 == 0 else r) * math.sin(k * math.pi / 5), 2.12, sz + (R if k % 2 == 0 else r) * math.cos(k * math.pi / 5)) for k in range(10)]
    poly([(sx, 2.12, sz)] + pts, [(0, 1 + k, 1 + (k + 1) % 10) for k in range(10)], STAR)
    # camera crane pointing at an outdoor castle set
    cx, cy = 3.2, -5.8
    box(cx - 1.0, cy - .8, .35, cx + 1.0, cy + .8, .75, LACQUER, bevel=.04)
    for wx in (cx - .7, cx + .7):
        for wy in (cy - .85, cy + .85):
            bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.32, depth=.16, location=(wx, wy, .32), rotation=(math.pi / 2, 0, 0))
            link(bpy.context.object, IRON)
    cyl(cx, cy, .75, 2.6, .18, IRON, verts=12)
    beam((cx + 1.6, cy, 1.7), (cx - 2.4, cy, 3.6), .18, GOLD)
    box(cx + 1.3, cy - .4, 1.1, cx + 2.1, cy + .4, 1.9, IRON, bevel=.04)
    with rotated((cx - 2.6, cy), -math.pi / 2):
        film_camera(cx - 2.6, cy, 3.55, s=1.5)
    # outdoor set: painted castle flat on struts, facing +x
    PAINT = mat_basic("paint_stone", (0.55, 0.5, 0.58), rough=.8)
    SKY = mat_basic("paint_sky", (0.25, 0.4, 0.65), rough=.8)
    fx = -7.8
    box(fx - .1, -8.4, 0, fx, -2.9, 5.6, SKY)
    box(fx, -7.8, 0, fx + .12, -3.5, 3.0, PAINT)
    for (ya, yb) in ((-8.1, -6.9), (-4.4, -3.2)):
        box(fx, ya, 0, fx + .12, yb, 4.4, PAINT)
        for k in range(3):
            box(fx, ya + k * .45, 4.4, fx + .12, ya + k * .45 + .28, 4.8, PAINT)
    for k in range(6):
        box(fx, -6.8 + k * .55, 3.0, fx + .12, -6.8 + k * .55 + .3, 3.35, PAINT)
    box(fx + .12, -6.2, 0, fx + .14, -5.0, 2.0, GLASS_DARK)
    for yw in (-7.5, -3.8):
        box(fx + .12, yw - .15, 2.8, fx + .14, yw + .15, 3.5, GLASS_DARK)
    for yb in (-8.0, -5.6, -3.2):
        beam((fx - .1, yb, 4.0), (fx - 1.4, yb, 0), .1, WOOD)
    # stage lights aimed at the set, director's chair
    for (lx, ly) in ((-3.0, -2.6), (-2.2, -8.6)):
        ang = math.atan2(-7.6 - lx, -(-5.6 - ly))
        with rotated((lx, ly), ang):
            stage_light(lx, ly, 3.0, tilt=.3, energy=350)
    chx, chy = .2, -3.6
    for (px, py) in ((chx - .3, chy - .25), (chx + .3, chy - .25), (chx - .3, chy + .25), (chx + .3, chy + .25)):
        box(px - .03, py - .03, 0, px + .03, py + .03, .75 if py > chy else .5, WOOD)
    box(chx - .3, chy - .25, .5, chx + .3, chy + .25, .55, CLOTH)
    box(chx - .3, chy + .22, .75, chx + .3, chy + .27, 1.15, CLOTH)
    street_lamp(7.8, -8.6)


# ------------------------------------------------------------------ clinic (healer's infirmary)
def clinic():
    plot(-9.0, -9.0, 9.5, 7.5)
    ROOF_COPPER = mat_textured("roof_copper", "tiles", (0.14, 0.42, 0.36), (0.08, 0.3, 0.26), bump=.4)
    box(-8.7, -8.7, .08, -1.0, -.8, .1, GRASS)
    box(3.0, -8.7, .08, 9.2, -1.2, .1, GRASS)
    # main hall, gable to the front with a big green cross
    x0, x1, y0, y1 = -5.0, 1.0, -.5, 5.5
    box(x0 - .1, y0 - .1, 0, x1 + .1, y1 + .1, .4, STONE_L, bevel=.03)
    box(x0, y0, .4, x1, y1, 3.4, STONE_L, bevel=.02)
    box(x0, y0, 3.4, x1, y1, 6.4, WHITE_PLASTER, bevel=.02)
    timber_face_y(x0, x1, y0, 3.4, 6.4, spacing=1.5)
    timber_face_x(x1, y0, y1, 3.4, 6.4, spacing=1.5)
    tiled_roof_y(x0 - .2, x1 + .2, y0 - .3, y1 + .2, 6.4, 3.0, ROOF_COPPER)
    gable_tri_y(y0 - .05, x0 - .2, x1 + .2, 6.4, 3.0, WHITE_PLASTER)
    xc = (x0 + x1) / 2
    bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=1.15, depth=.12, location=(xc, y0 - .12, 7.9), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, mat_basic("plaque_dark", (0.05, 0.12, 0.1), rough=.6))
    bpy.ops.mesh.primitive_torus_add(major_radius=1.15, minor_radius=.07, location=(xc, y0 - .18, 7.9), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, GOLD)
    CROSS = mat_basic("cross_green", (0.1, 0.75, 0.3), rough=.4, emit=(0.15, 1.0, 0.4), emit_strength=1.6)
    cross_y(xc, y0 - .18, 7.9, s=1.6, m=CROSS)
    cyl(xc, y0 - .3, 9.3, 10.0, .06, GOLD, verts=8)
    cross_y(xc, y0 - .2, 10.55, s=1.2, m=CROSS, depth=.2)
    for xw in (x0 + .9, x1 - .9):
        window_y(xw, y0 - .02, 4.9, .7, 1.2, glass=GLASS)
    for yw in (y0 + 1.2, y0 + 4.2):
        window_x(x1 + .02, yw, 4.9, .7, 1.2, glass=GLASS)
    arch_opening(xc, y0, .4, 1.8, 2.9, m=STONE, inner=WOOD)
    for xw in (x0 + .9, x1 - .9):
        arch_opening(xw, y0, 1.0, 1.0, 1.9, m=STONE, inner=GLASS)
    # hanging cross sign by the door
    beam((x0 - .1, y0 - .05, 3.1), (x0 - .1, y0 - 1.5, 3.1), .08, IRON)
    box(x0 - .55, y0 - 1.25, 1.95, x0 + .35, y0 - 1.15, 2.95, WHITE_PLASTER, bevel=.02)
    cross_y(x0 - .1, y0 - 1.25, 2.45, s=.7, depth=.06)
    # infirmary ward with open arcade and beds
    wx0, wx1, wy0, wy1 = x1, 8.6, 2.0, 5.5
    box(wx0, wy0, 0, wx1, wy1, 4.0, WHITE_PLASTER, bevel=.02)
    box(wx0, -.2, 0, wx1 + .1, wy0, .3, STONE_L)
    for k in range(6):
        px = wx0 + .3 + k * (wx1 - wx0 - .6) / 5
        cyl(px, -.05, .3, 3.3, .14, STONE_L, verts=12)
        cyl(px, -.05, 3.2, 3.45, .22, STONE_L, verts=12)
    box(wx0, -.25, 3.4, wx1 + .1, .1, 3.75, STONE_L)
    poly([(wx0, -.7, 3.6), (wx1 + .3, -.7, 3.6), (wx1 + .3, wy0, 4.5), (wx0, wy0, 4.5)], [(0, 1, 2, 3)], ROOF_COPPER)
    tiled_roof_x(wx0, wx1, wy0, wy1, 4.0, 1.6, ROOF_COPPER, overhang=.3)
    gable_tri_x(wx1, wy0, wy1, 4.0, 1.6, WHITE_PLASTER)
    for k, c in enumerate((CLOTH, CLOTH_BLUE, CLOTH, CLOTH_BLUE, CLOTH)):
        bx = wx0 + .55 + k * (wx1 - wx0 - .6) / 5
        bed(bx, .35, bx + .85, 1.95, blanket=c, z=.3)
    for yw in (wy0 + .9, wy0 + 2.6):
        window_x(wx1 + .02, yw, 2.2, .7, 1.1, glass=GLASS)
    for k in range(3):
        bx = wx0 + 1.2 + k * 2.6
        lantern(bx, .2, 2.9, (0, 1), light=40)
    # apothecary tower with copper dome and green crystal
    round_tower(-6.6, 4.2, 1.3, 8.0, wall=WHITE_PLASTER, roof=None, windows=MAGIC_G, nwin=2)
    dome(-6.6, 4.2, 8.3, 1.4, m=ROOF_COPPER, drum=STONE_L, drum_h=.5)
    crystal(-6.6, 4.2, 10.6, .45, MAGIC_G, light=90, color=(0.3, 1.0, 0.45))
    # healing well with the rod of Asclepius
    hx, hy = -3.6, -4.8
    cyl(hx, hy, 0, .7, 1.7, MARBLE, verts=40)
    cyl(hx, hy, .62, .72, 1.5, WATER_G, verts=40)
    cyl(hx, hy, .7, 1.3, .35, MARBLE, verts=16)
    cyl(hx, hy, 1.3, 4.6, .08, GOLD, verts=10)
    sphere(hx, hy, 4.65, .14, GOLD)
    SNAKE = mat_basic("snake", (0.1, 0.45, 0.2), rough=.4, metal=.3)
    for i in range(40):
        t = i / 39
        a = t * 3.2 * math.tau
        sphere(hx + math.cos(a) * .2, hy + math.sin(a) * .2, 1.5 + t * 2.8, .1 - t * .02, SNAKE, sub=1)
    sphere(hx + .25, hy - .12, 4.38, .13, SNAKE, sub=2, scale=(1.4, 1, .8))
    point_light(hx, hy, 1.5, 120, (0.3, 1.0, 0.5), .6)
    # herb garden and drying rack
    for k in range(3):
        bx0, by0 = -8.2, -7.8 + k * 2.2
        box(bx0, by0, 0, bx0 + 2.6, by0 + 1.4, .45, WOOD, bevel=.02)
        box(bx0 + .1, by0 + .1, .45, bx0 + 2.5, by0 + 1.3, .5, DIRT)
        for j in range(5):
            sphere(bx0 + .35 + j * .48, by0 + .7, .7, .24, LEAF2 if (j + k) % 2 else LEAF, sub=2, scale=(1, 1, .8))
    for s in (-1, 1):
        box(-5.2 + s * 1.2 - .05, -8.0, 0, -5.2 + s * 1.2 + .05, -7.9, 2.1, WOOD)
    beam((-6.5, -7.95, 2.0), (-3.9, -7.95, 2.0), .07, WOOD)
    for k in range(6):
        sphere(-6.1 + k * .45, -7.95, 1.75, .14, LEAF2, sub=1, scale=(1, 1, 1.6))
    # washing lines with linen and bandages
    for ly in (-4.4, -6.8):
        for lx in (3.8, 8.8):
            cyl(lx, ly, 0, 2.5, .06, WOOD, verts=8)
        beam((3.8, ly, 2.35), (8.8, ly, 2.35), .02, CHALK)
        for k in range(4):
            sx = 4.2 + k * 1.15
            box(sx, ly - .02, 1.2 + (k % 2) * .25, sx + .9, ly + .02, 2.35, LINEN)
    # stretcher by the door
    for s in (-1, 1):
        beam((xc + 1.5, y0 - 1.6 + s * .3, .25), (xc + 3.6, y0 - 1.6 + s * .3, .25), .06, WOOD)
    box(xc + 1.8, y0 - 1.85, .25, xc + 3.3, y0 - 1.35, .3, LINEN)
    street_lamp(1.6, -8.4)


# ------------------------------------------------------------------ shop (emporium with stalls)
def shop():
    plot(-9.0, -8.0, 7.5, 6.5)
    x0, x1, y0, y1 = -6.0, 3.5, 0.0, 5.5
    box(x0 - .1, y0 - .1, 0, x1 + .1, y1 + .1, .35, STONE_L, bevel=.03)
    box(x0, y0, .35, x1, y1, 3.4, STONE, bevel=.02)
    box(x0 - .3, y0 - .35, 3.25, x1 + .3, y1, 3.4, TIMBER)
    box(x0 - .3, y0 - .35, 3.4, x1 + .3, y1, 6.2, PLASTER, bevel=.02)
    timber_face_y(x0 - .3, x1 + .3, y0 - .35, 3.4, 6.2, spacing=1.2)
    timber_face_x(x1 + .3, y0 - .35, y1, 3.4, 6.2, spacing=1.2)
    tiled_roof_x(x0 - .3, x1 + .3, y0 - .35, y1, 6.2, 3.0, ROOF_RED)
    gable_tri_x(x1 + .3, y0 - .35, y1, 6.2, 3.0, PLASTER)
    gable_tri_x(x0 - .3, y0 - .35, y1, 6.2, 3.0, PLASTER)
    for xw in (-4.8, -2.4, 0, 2.4):
        window_y(xw, y0 - .41, 4.8, .7, 1.1, glass=GLASS, shutters=True, box_flowers=True)
    window_x(x1 + .36, 2.6, 4.8, .7, 1.1, glass=GLASS, shutters=True)
    # two deep display windows full of goods
    POT = (MAGIC, MAGIC_G, MAGIC_V, GLASS_RED)
    rnd = random.Random(5)
    for dxc in (-4.4, -1.4):
        box(dxc - 1.15, y0 - .7, .35, dxc + 1.15, y0, .75, WOOD, bevel=.02)
        box(dxc - 1.1, y0 - .02, .75, dxc + 1.1, y0 + .02, 2.8, GLASS)
        box(dxc - 1.15, y0 - .7, 2.8, dxc + 1.15, y0, 3.0, WOOD)
        for sx in (-1.15, 1.07):
            box(dxc + sx, y0 - .7, .75, dxc + sx + .08, y0, 2.8, WOOD)
        box(dxc - 1.05, y0 - .6, 1.75, dxc + 1.05, y0 - .1, 1.8, WOOD)
        for k in range(5):
            potion(dxc - .85 + k * .42, y0 - .35, 1.8, .11, POT[k % 4])
        for k in range(3):
            c = (CLOTH, CLOTH_BLUE, CLOTH_GOLD)[k]
            bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.16, depth=.9, location=(dxc - .6 + k * .6, y0 - .35, .92), rotation=(0, math.pi / 2, .3))
            link(bpy.context.object, c)
        bpy.ops.mesh.primitive_torus_add(major_radius=.17, minor_radius=.05, location=(dxc + .4, y0 - .35, 2.3), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, GOLD)
    # open door and counter hatch
    box(.3, y0 - .15, .35, 1.7, y0 + .02, 2.8, GLASS_DARK)
    box(.25, y0 - .9, .35, .35, y0 - .1, 2.75, WOOD)
    box(.2, y0 - .2, 2.8, 1.8, y0 + .02, 3.05, STONE_L)
    box(2.1, y0 - .1, 1.1, 3.3, y0 + .02, 2.6, GLASS)
    box(2.0, y0 - .55, 1.05, 3.4, y0, 1.15, WOOD)
    cyl(2.7, y0 - .3, 1.15, 1.6, .03, GOLD, verts=8)
    beam((2.4, y0 - .3, 1.6), (3.0, y0 - .3, 1.6), .03, GOLD)
    for s in (-1, 1):
        cyl(2.7 + s * .3, y0 - .3, 1.3, 1.34, .12, GOLD, verts=12)
    # long striped awning
    n = 16
    for k in range(n):
        xa = x0 - .2 + k * (x1 - x0 + .4) / n
        xb = xa + (x1 - x0 + .4) / n
        m = CLOTH_GOLD if k % 2 else CLOTH_GREEN
        poly([(xa, y0 - .05, 3.15), (xb, y0 - .05, 3.15), (xb, y0 - 1.7, 2.75), (xa, y0 - 1.7, 2.75)], [(0, 1, 2, 3)], m)
        sphere((xa + xb) / 2, y0 - 1.72, 2.7, .17, m, sub=2, scale=(1.3, .3, .8))
    # big hanging sign with a coin pouch
    beam((x1 + .3, y0 - .5, 5.6), (x1 + 2.2, y0 - .5, 5.6), .1, IRON)
    beam((x1 + .3, y0 - .5, 4.7), (x1 + 1.4, y0 - .5, 5.6), .07, IRON)
    for s in (-1, 1):
        beam((x1 + 1.35 + s * .5, y0 - .5, 5.6), (x1 + 1.35 + s * .5, y0 - .5, 5.1), .03, IRON)
    coin_pouch_sign_y(x1 + 1.35, y0 - .5, 4.45, s=1.0)
    # shields and a sword rack on the side wall, armour stand
    for (yy, c) in ((.9, CLOTH_BLUE), (2.3, CLOTH), (3.7, CLOTH_GREEN)):
        shield_x(x1, yy, 2.2, r=.5, m=c)
    box(x1 + .6, 4.3, 0, x1 + .8, 5.4, .2, WOOD)
    box(x1 + .6, 4.3, 1.1, x1 + .8, 5.4, 1.2, WOOD)
    for k in range(4):
        sword(x1 + .7, 4.45 + k * .28, .35)
    armor_stand(x1 + 1.6, -1.2)
    # outdoor stalls: cloth and potions
    stall(-7.6, -6.2, -4.4, -4.6, CLOTH_GOLD, CLOTH)
    for k, c in enumerate((CLOTH, CLOTH_BLUE, CLOTH_PURPLE, CLOTH_GREEN, CLOTH_GOLD, CLOTH_WHITE)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.17, depth=.65, location=(-7.25 + k * .48, -5.85, 1.2), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, c)
    stall(-2.2, -6.2, 1.0, -4.6, CLOTH_PURPLE, CLOTH_WHITE)
    box(-2.0, -5.8, 1.02, .8, -5.5, 1.3, WOOD)
    for k in range(7):
        potion(-1.8 + k * .43, -5.95, 1.02, .12, POT[k % 4])
        potion(-1.7 + k * .43, -5.65, 1.3, .1, POT[(k + 2) % 4])
    # goods outside: barrels of apples, sacks, crates, a handcart
    APPLE = mat_basic("apple", (0.6, 0.06, 0.05), rough=.4)
    for (bx, by) in ((-5.6, -1.2), (-4.9, -1.5)):
        barrel(bx, by)
        for j in range(5):
            sphere(bx + math.cos(j * 1.3) * .15, by + math.sin(j * 1.3) * .15, .86, .1, APPLE, sub=1)
    crate(-6.4, -.9, .6, rot=.2)
    crate(-6.3, -.9, .45, rot=.5, z=.6)
    handcart(4.9, -5.4, rot=.5)
    barrel(4.6, -2.6)
    barrel(5.2, -2.9)
    street_lamp(-8.4, -7.4)


# ------------------------------------------------------------------ stage 6a placeholders: temple, workshop, school
# Simple stand-ins for the temporary five-district map, built only from existing parts. The final look comes with
# the graphic rework of the map.
def temple():
    plot(-7.0, -9.0, 7.0, 7.0, m=STONE_L)
    x0, x1, y0, y1 = -4.5, 4.5, -2.5, 6.0
    # nave: white stone, ridge along y so the gable faces the square
    box(x0 - .2, y0 - .2, 0, x1 + .2, y1 + .2, .5, STONE_L, bevel=.04)
    box(x0, y0, .5, x1, y1, 7.0, WHITE_PLASTER, bevel=.03)
    for xq in (x0, x1):
        for k in range(4):
            yq = y0 + .6 + k * (y1 - y0 - 1.2) / 3
            box(xq - .35, yq - .3, .5, xq + .35, yq + .3, 6.2, STONE_L, bevel=.03)
    for k in range(3):
        yc = y0 + 1.6 + k * 2.4
        arch_opening(yc, x1, 2.0, 1.0, 3.4, inner=GLASS, axis="x", face=1)
    tiled_roof_y(x0 - .1, x1 + .1, y0, y1, 7.0, 3.6, ROOF_SLATE)
    gable_tri_y(y0, x0, x1, 7.0, 3.6, WHITE_PLASTER)
    # rose window over the portal
    bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=1.1, depth=.15, location=(0, y0 - .06, 8.0), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, GLASS)
    bpy.ops.mesh.primitive_torus_add(major_radius=1.15, minor_radius=.12, location=(0, y0 - .12, 8.0), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, STONE_L)
    arch_opening(0, y0, .5, 2.0, 3.8, inner=WOOD)
    # bell tower at the back corner
    tx0, tx1, ty0, ty1 = x1 - 1.2, x1 + 1.8, y1 - 3.0, y1
    box(tx0, ty0, 0, tx1, ty1, 13.0, STONE_L, bevel=.04)
    for (a, b) in ((tx0, ty0), (tx1, ty0), (tx1, ty1)):
        box(a - .2, b - .2, 0, a + .2, b + .2, 13.0, STONE, bevel=.03)
    window_y((tx0 + tx1) / 2, ty0 - .02, 10.8, .7, 1.6, glass=GLASS_DARK, frame=STONE)
    window_x(tx1 + .02, (ty0 + ty1) / 2, 10.8, .7, 1.6, glass=GLASS_DARK, frame=STONE)
    box(tx0 - .2, ty0 - .2, 13.0, tx1 + .2, ty1 + .2, 13.35, STONE)
    pyramid_roof(tx0, ty0, tx1, ty1, 13.35, 5.0, ROOF_SLATE)
    # steps, braziers and banners on the square
    for i in range(3):
        box(-2.4 + i * .25, y0 - 1.6 + i * .5, 0, 2.4 - i * .25, y0 + .1, .15 * (i + 1), STONE_L)
    brazier(-3.4, y0 - 1.8)
    brazier(3.4, y0 - 1.8)
    banner_pole(x0 - 1.4, y0 - 4.5, 6.0, CLOTH_WHITE)
    banner_pole(x1 + .6, y0 - 4.5, 6.0, CLOTH_WHITE)
    for k in range(2):
        tree(x0 - 1.3, y1 - 1.0 - k * 3.2, 5.0, 1.1, LEAF2)


def workshop():
    plot(-7.0, -8.0, 7.0, 6.0, m=DIRT)
    house(-5.5, -1.0, 8.0, 5.5, 1, PLASTER, ROOF_RED, rise=2.8, seed=211)
    # open shed with a forge beside the house
    sx0, sx1, sy0, sy1 = 3.0, 6.3, -1.0, 4.5
    for (a, b) in ((sx0, sy0), (sx1, sy0), (sx0, sy1), (sx1, sy1)):
        box(a - .15, b - .15, 0, a + .15, b + .15, 3.0, TIMBER)
    box(sx0 - .3, sy0 - .5, 3.0, sx1 + .3, sy1 + .3, 3.2, WOOD)
    box(sx0 + .3, sy1 - 1.6, 0, sx0 + 1.8, sy1 - .3, 1.0, STONE, bevel=.03)
    sphere(sx0 + 1.05, sy1 - .95, 1.1, .3, FLAME, sub=2, scale=(1.4, 1.2, .5))
    point_light(sx0 + 1.05, sy1 - .95, 1.6, 80, (1.0, .5, .18), .2)
    box(sx0 + .8, sy1 - 1.4, 1.0, sx0 + 1.3, sy1 - .5, 4.6, STONE, bevel=.02)
    # anvil, workbench and goods in the yard
    box(sx0 + 1.6, sy0 + .9, 0, sx0 + 2.1, sy0 + 1.4, .6, DARKSTONE)
    box(sx0 + 1.3, sy0 + .95, .6, sx0 + 2.4, sy0 + 1.35, .85, IRON)
    box(-5.0, -5.0, 0, -1.5, -4.0, .9, WOOD)
    box(-5.1, -5.1, .9, -1.4, -3.9, 1.0, WOOD)
    for k in range(3):
        crate(-6.0 + k * .8, -6.6, .6, rot=.2 * k)
    crate(-5.6, -6.6, .45, rot=.4, z=.6)
    barrel(2.6, -5.8)
    barrel(3.3, -6.1)
    handcart(5.0, -5.6, rot=.4)
    street_lamp(-6.4, -7.4)


def school():
    plot(-8.0, -8.0, 8.0, 6.0)
    x0, x1, y0, y1 = -5.5, 5.5, -.5, 5.0
    box(x0 - .1, y0 - .1, 0, x1 + .1, y1 + .1, .4, STONE_L, bevel=.03)
    box(x0, y0, .4, x1, y1, 3.6, STONE_L, bevel=.02)
    box(x0 - .1, y0 - .1, 3.6, x1 + .1, y1 + .1, 3.85, STONE)
    box(x0, y0, 3.85, x1, y1, 6.8, PLASTER_ROSE, bevel=.02)
    box(x0 - .15, y0 - .15, 6.8, x1 + .15, y1 + .15, 7.05, STONE_L)
    for k in range(5):
        xc = x0 + 1.1 + k * 2.2
        if abs(xc) < 1.2:
            arch_opening(xc, y0, .4, 1.6, 2.8, inner=GLASS_ROSE)
        else:
            window_y(xc, y0 - .02, 1.9, .8, 1.3, glass=GLASS, frame=STONE)
        window_y(xc, y0 - .02, 5.3, .8, 1.5, glass=GLASS_ROSE, frame=STONE_L, box_flowers=True)
    for k in range(2):
        window_x(x1 + .02, y0 + 1.6 + k * 2.4, 5.3, .8, 1.5, glass=GLASS, frame=STONE_L)
    tiled_roof_x(x0 - .15, x1 + .15, y0 - .15, y1 + .15, 7.05, 2.8, ROOF)
    gable_tri_x(x1 + .15, y0 - .15, y1 + .15, 7.05, 2.8, PLASTER_ROSE)
    gable_tri_x(x0 - .15, y0 - .15, y1 + .15, 7.05, 2.8, PLASTER_ROSE)
    dome(0, (y0 + y1) / 2, 9.4, 1.3, m=COPPER)
    # walled garden with a fountain in front
    hedge(-7.4, -7.4, -1.4, -6.8)
    hedge(1.4, -7.4, 7.4, -6.8)
    hedge(-7.4, -7.4, -6.8, -1.2)
    hedge(6.8, -7.4, 7.4, -1.2)
    fountain(-4.0, -3.8, r=1.0)
    for xb in (3.2, 5.0):
        sphere(xb, -3.8, .5, .55, LEAF, sub=2, scale=(1, 1, .8))
    wall_banner_y(x0 + 1.0, y0 - .02, 6.6, CLOTH_PURPLE, w=.6, l=2.2, emblem=GOLD)
    wall_banner_y(x1 - 1.0, y0 - .02, 6.6, CLOTH_PURPLE, w=.6, l=2.2, emblem=GOLD)
    street_lamp(-.9, -7.2)
    street_lamp(.9, -7.2)


# ------------------------------------------------------------------ decor: the filler houses and trees of the map
# town_map.py bakes them into the background where they hide no lot; with the decor layer, the ones that would hide a
# lot become sprites of their own, drawn in depth order with the buildings. Origin of a house: the corner of its
# footprint (front faces -y); origin of a tree: its trunk.
DECOR_HOUSES = {  # name: (width, depth, floors, wall, roof, rise, seed, height)
    "house_a": (6.0, 5.0, 1, PLASTER, ROOF_RED, 2.6, 101, 7.4),
    "house_b": (7.0, 5.5, 2, PLASTER_B, ROOF_SLATE, 3.0, 102, 10.6),
    "house_c": (5.0, 5.0, 1, PLASTER_ROSE, ROOF, 2.4, 103, 7.0),
    "house_d": (8.0, 6.0, 2, PLASTER, ROOF_RED, 3.2, 104, 11.0),
    "house_e": (5.5, 4.5, 1, PLASTER_B, ROOF_RED, 2.4, 105, 7.0),
    # stage 6a: houses that give the districts their look
    "villa": (9.0, 7.0, 2, WHITE_PLASTER, ROOF_SLATE, 3.2, 106, 12.0),       # Upper Town
    "shack": (4.5, 4.0, 1, WOOD, ROOF_RED, 2.2, 107, 7.0),                   # Lower Town
    "house_rose": (6.0, 5.0, 2, PLASTER_ROSE, ROOF, 2.8, 108, 10.6),         # Rose Street
    "warehouse": (10.0, 7.0, 1, WOOD, ROOF_SLATE, 2.8, 109, 8.0),            # the Harbour
}
DECOR_TREES = {  # name: (height, crown radius, leaves, height with the crown)
    "tree_a": (6.0, 2.0, LEAF, 8.0),
    "tree_b": (5.0, 1.7, LEAF2, 6.7),
    "tree_c": (7.0, 2.3, LEAF, 9.3),
    "tree_d": (4.2, 1.5, LEAF2, 5.7),
}


def decor_house(name):
    w, d, floors, wall, roof, rise, seed, _ = DECOR_HOUSES[name]
    house(0, 0, w, d, floors, wall, roof, rise=rise, seed=seed)


def decor_tree(name):
    h, r, m, _ = DECOR_TREES[name]
    tree(0, 0, h, r, m)


BROTHEL_VARIANTS = {
    "brothel_2": dict(wall=PLASTER, roof=ROOF_RED, cloth=CLOTH_PURPLE, canopy=CLOTH_PURPLE, turret="onion", seed=31, emblem=(.7, .35, 1)),
    "brothel_3": dict(wall=PLASTER_B, roof=ROOF_SLATE, cloth=CLOTH_BLUE, canopy=CLOTH_BLUE, turret="square", seed=32, emblem=(.35, .6, 1)),
    "brothel_4": dict(wall=mat_textured("plaster_teal", "plaster", (0.25, 0.42, 0.4), (0.18, 0.32, 0.3), bump=.15), roof=ROOF, cloth=CLOTH_GREEN,
                      canopy=CLOTH_GOLD, turret="cone", seed=33, emblem=(.3, 1, .5), floors=1, width=7.0, dormers=2),
    "brothel_5": dict(wall=PLASTER_ROSE, roof=ROOF_RED, cloth=CLOTH_GOLD, canopy=CLOTH_GOLD, turret="onion", seed=34, emblem=(1, .75, .3), width=9.0, dormers=3),
    "brothel_6": dict(wall=mat_textured("plaster_plum2", "plaster", (0.34, 0.2, 0.36), (0.25, 0.14, 0.27), bump=.15), roof=ROOF_SLATE, cloth=CLOTH_GOLD,
                      canopy=CLOTH_PURPLE, turret="square", seed=35, emblem=(1, .3, .8)),
    "brothel_7": dict(wall=mat_textured("plaster_wine", "plaster", (0.35, 0.08, 0.12), (0.25, 0.05, 0.08), bump=.15), roof=ROOF, cloth=CLOTH_GOLD,
                      canopy=CLOTH, turret="cone", seed=36, emblem=(1, .25, .3), floors=3, width=9.0, dormers=3),
}


BUILDINGS = {
    "golden_rose": lambda: brothel(),
    "town_hall": town_hall,
    "bank": bank,
    "prison": prison,
    "city_gate": city_gate,
    "arena": arena,
    "clinic": clinic,
    "studio": studio,
    "centre": centre,
    "farm": farm,
    "player_house": player_house,
    "shop": shop,
    "slave_market": slave_market,
    "temple": temple,
    "workshop": workshop,
    "school": school,
}
for _k, _v in BROTHEL_VARIANTS.items():
    BUILDINGS[_k] = (lambda kw: (lambda: brothel(**kw)))(_v)
for _k in DECOR_HOUSES:
    BUILDINGS[_k] = (lambda n: (lambda: decor_house(n)))(_k)
for _k in DECOR_TREES:
    BUILDINGS[_k] = (lambda n: (lambda: decor_tree(n)))(_k)

if __name__ == "__main__":
    name, out, samples = sys.argv[1], sys.argv[2], int(sys.argv[3])
    BUILDINGS[name]()
    setup_render(out, samples=samples, mode="sprite")
    render()
