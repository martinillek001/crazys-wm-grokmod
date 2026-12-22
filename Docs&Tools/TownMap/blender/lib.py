import os
"""Shared library: materials, primitives and building parts for the WhoreMaster fantasy town (Blender bpy + Cycles)."""
import bpy, bmesh, math, random, sys, time
from mathutils import Vector, Euler

random.seed(7)
CHIMNEY_LOG = []  # chimney tops (local m) in build order, for smoke emitters

bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene
COL = S.collection

# ---------------------------------------------------------------- materials
MATS = {}


def _bsdf(m):
    return m.node_tree.nodes["Principled BSDF"]


def mat_basic(name, color, rough=0.7, metal=0.0, emit=None, emit_strength=0.0):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = _bsdf(m)
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = emit_strength
    MATS[name] = m
    return m


def mat_textured(name, kind, c1, c2, scale=1.0, rough=0.8, bump=0.3, mortar=None):
    """Procedural textures in object space: stone, plaster, wood, tiles, cobble, grass, dirt."""
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    N, L = nt.nodes, nt.links
    b = _bsdf(m)
    b.inputs["Roughness"].default_value = rough
    tc = N.new("ShaderNodeTexCoord")
    mp = N.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (scale, scale, scale)
    L.new(tc.outputs["Object"], mp.inputs["Vector"])
    noise = N.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 6.0
    noise.inputs["Detail"].default_value = 8.0
    L.new(mp.outputs["Vector"], noise.inputs["Vector"])
    ramp = N.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (*c1, 1)
    ramp.color_ramp.elements[1].color = (*c2, 1)
    bp = N.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = bump
    height = None
    if kind in ("stone", "tiles", "brick"):
        br = N.new("ShaderNodeTexBrick")
        if kind == "tiles":
            br.inputs["Scale"].default_value = 5.0
            br.inputs["Mortar Size"].default_value = 0.025
            br.inputs["Brick Width"].default_value = 0.35
            br.inputs["Row Height"].default_value = 0.22
        elif kind == "brick":
            br.inputs["Scale"].default_value = 6.0
            br.inputs["Mortar Size"].default_value = 0.02
        else:
            br.inputs["Scale"].default_value = 2.2
            br.inputs["Mortar Size"].default_value = 0.03
            br.inputs["Brick Width"].default_value = 0.9
            br.inputs["Row Height"].default_value = 0.4
        br.offset = 0.5
        sx = N.new("ShaderNodeSeparateXYZ")
        L.new(mp.outputs["Vector"], sx.inputs["Vector"])
        ad = N.new("ShaderNodeMath")
        ad.operation = "ADD"
        L.new(sx.outputs["X"], ad.inputs[0])
        L.new(sx.outputs["Y"], ad.inputs[1])
        cb = N.new("ShaderNodeCombineXYZ")
        L.new(ad.outputs["Value"], cb.inputs["X"])
        L.new(sx.outputs["Z"], cb.inputs["Y"])
        L.new(cb.outputs["Vector"], br.inputs["Vector"])
        mix = N.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs["Factor"].default_value = 0.6
        L.new(noise.outputs["Fac"], ramp.inputs["Fac"])
        br.inputs["Color1"].default_value = (*c1, 1)
        br.inputs["Color2"].default_value = (*c2, 1)
        br.inputs["Mortar"].default_value = (*(mortar or (0.12, 0.11, 0.1)), 1)
        L.new(br.outputs["Color"], mix.inputs["A"])
        L.new(ramp.outputs["Color"], mix.inputs["B"])
        mix.blend_type = "OVERLAY"
        L.new(mix.outputs["Result"], b.inputs["Base Color"])
        height = br.outputs["Fac"]
    elif kind == "cobble":
        vo = N.new("ShaderNodeTexVoronoi")
        vo.feature = "DISTANCE_TO_EDGE"
        vo.inputs["Scale"].default_value = 3.5
        L.new(mp.outputs["Vector"], vo.inputs["Vector"])
        vc = N.new("ShaderNodeTexVoronoi")
        vc.inputs["Scale"].default_value = 3.5
        L.new(mp.outputs["Vector"], vc.inputs["Vector"])
        L.new(vc.outputs["Color"], ramp.inputs["Fac"])
        mr = N.new("ShaderNodeMapRange")
        mr.inputs["From Max"].default_value = 0.08
        L.new(vo.outputs["Distance"], mr.inputs["Value"])
        mix = N.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        L.new(mr.outputs["Result"], mix.inputs["Factor"])
        mix.inputs["A"].default_value = (*(mortar or (0.08, 0.07, 0.06)), 1)
        L.new(ramp.outputs["Color"], mix.inputs["B"])
        L.new(mix.outputs["Result"], b.inputs["Base Color"])
        height = mr.outputs["Result"]
    elif kind == "wood":
        wv = N.new("ShaderNodeTexWave")
        wv.inputs["Scale"].default_value = 3.0
        wv.inputs["Distortion"].default_value = 6.0
        wv.inputs["Detail"].default_value = 4.0
        L.new(mp.outputs["Vector"], wv.inputs["Vector"])
        L.new(wv.outputs["Fac"], ramp.inputs["Fac"])
        L.new(ramp.outputs["Color"], b.inputs["Base Color"])
        height = wv.outputs["Fac"]
    else:  # plaster, grass, dirt
        if kind == "grass":
            noise.inputs["Scale"].default_value = 2.0
            n2 = N.new("ShaderNodeTexNoise")
            n2.inputs["Scale"].default_value = 60.0
            L.new(mp.outputs["Vector"], n2.inputs["Vector"])
            height = n2.outputs["Fac"]
        L.new(noise.outputs["Fac"], ramp.inputs["Fac"])
        L.new(ramp.outputs["Color"], b.inputs["Base Color"])
        if height is None:
            height = noise.outputs["Fac"]
    L.new(height, bp.inputs["Height"])
    L.new(bp.outputs["Normal"], b.inputs["Normal"])
    MATS[name] = m
    return m


# palette (linear-ish values)
STONE = mat_textured("stone", "stone", (0.32, 0.30, 0.28), (0.22, 0.2, 0.19), bump=0.6)
STONE_L = mat_textured("stone_light", "stone", (0.55, 0.52, 0.47), (0.4, 0.38, 0.35), bump=0.5)
PLASTER = mat_textured("plaster", "plaster", (0.72, 0.6, 0.48), (0.6, 0.48, 0.38), bump=0.15)
PLASTER_ROSE = mat_textured("plaster_rose", "plaster", (0.55, 0.24, 0.28), (0.42, 0.16, 0.2), bump=0.15)
PLASTER_B = mat_textured("plaster_b", "plaster", (0.62, 0.62, 0.55), (0.5, 0.5, 0.45), bump=0.15)
TIMBER = mat_textured("timber", "wood", (0.09, 0.05, 0.035), (0.05, 0.03, 0.02), scale=2, bump=0.2)
WOOD = mat_textured("wood", "wood", (0.25, 0.14, 0.07), (0.14, 0.08, 0.04), scale=2, bump=0.2)
ROOF = mat_textured("roof", "tiles", (0.16, 0.12, 0.2), (0.1, 0.08, 0.13), bump=0.5, mortar=(0.03, 0.03, 0.04))
ROOF_RED = mat_textured("roof_red", "tiles", (0.42, 0.13, 0.08), (0.3, 0.09, 0.06), bump=0.5, mortar=(0.06, 0.03, 0.02))
ROOF_SLATE = mat_textured("roof_slate", "tiles", (0.16, 0.19, 0.22), (0.1, 0.12, 0.14), bump=0.5)
COBBLE = mat_textured("cobble", "cobble", (0.33, 0.29, 0.25), (0.2, 0.18, 0.16), scale=1.0, bump=0.8)
GRASS = mat_textured("grass", "grass", (0.17, 0.25, 0.07), (0.07, 0.13, 0.04), scale=0.25, bump=0.2)
DIRT = mat_textured("dirt", "plaster", (0.24, 0.18, 0.12), (0.16, 0.12, 0.08), scale=0.5, bump=0.3)
GLASS = mat_basic("glass", (0.6, 0.35, 0.12), rough=0.3, emit=(1.0, 0.5, 0.18), emit_strength=1.6)
GLASS_ROSE = mat_basic("glass_rose", (0.6, 0.2, 0.25), rough=0.3, emit=(1.0, 0.28, 0.36), emit_strength=1.6)
GLASS_DARK = mat_basic("glass_dark", (0.03, 0.04, 0.06), rough=0.1)
GOLD = mat_basic("gold", (1.0, 0.72, 0.3), rough=0.35, metal=1.0)
IRON = mat_basic("iron", (0.04, 0.04, 0.045), rough=0.5, metal=0.8)
CLOTH = mat_basic("cloth", (0.45, 0.05, 0.14), rough=0.9)
CLOTH_PINK = mat_basic("cloth_pink", (0.8, 0.22, 0.38), rough=0.9)
LEAF = mat_textured("leaf", "plaster", (0.06, 0.14, 0.05), (0.03, 0.07, 0.03), scale=2, bump=0.6)
LEAF2 = mat_textured("leaf2", "plaster", (0.12, 0.16, 0.04), (0.06, 0.09, 0.02), scale=2, bump=0.6)
BARK = mat_textured("bark", "wood", (0.12, 0.08, 0.05), (0.06, 0.04, 0.03), scale=4, bump=0.6)
FLOWER = mat_basic("flower", (0.9, 0.15, 0.3), rough=0.6)
FLOWER2 = mat_basic("flower2", (0.95, 0.7, 0.2), rough=0.6)
FLAME = mat_basic("flame", (1, 0.6, 0.25), emit=(1, 0.55, 0.2), emit_strength=25.0)


# ---------------------------------------------------------------- primitives
def link(o, m=None):
    if m is not None:
        o.data.materials.append(m)
    return o


def box(x0, y0, z0, x1, y1, z1, m, bevel=0.0, name="box", rot=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    o = bpy.context.object
    o.name = name
    o.scale = (abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))
    if rot:
        o.rotation_euler = rot
    bpy.ops.object.transform_apply(scale=True)
    if bevel > 0:
        md = o.modifiers.new("bv", "BEVEL")
        md.width = bevel
        md.segments = 2
    return link(o, m)


def beam(p, q, t, m):
    """Square beam of thickness t between 3D points p and q."""
    p, q = Vector(p), Vector(q)
    d = q - p
    bpy.ops.mesh.primitive_cube_add(size=1, location=(p + q) / 2)
    o = bpy.context.object
    o.scale = (t, t, d.length)
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    bpy.ops.object.transform_apply(scale=True)
    return link(o, m)


def cyl(x, y, z0, z1, r, m, verts=24, r2=None):
    if r2 is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=z1 - z0, location=(x, y, (z0 + z1) / 2))
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r, radius2=r2, depth=z1 - z0, location=(x, y, (z0 + z1) / 2))
    o = bpy.context.object
    bpy.ops.object.shade_smooth()
    return link(o, m)


def sphere(x, y, z, r, m, sub=2, scale=(1, 1, 1)):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=r, location=(x, y, z))
    o = bpy.context.object
    o.scale = scale
    bpy.ops.object.shade_smooth()
    return link(o, m)


def poly(verts, faces, m, name="poly"):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    o = bpy.data.objects.new(name, me)
    COL.objects.link(o)
    return link(o, m)


def point_light(x, y, z, energy, color=(1.0, 0.6, 0.3), radius=0.1):
    ld = bpy.data.lights.new("pl", "POINT")
    ld.energy = energy
    ld.color = color
    ld.shadow_soft_size = radius
    o = bpy.data.objects.new("pl", ld)
    o.location = (x, y, z)
    COL.objects.link(o)
    return o


# ---------------------------------------------------------------- building parts
def window_y(xc, y, zc, w, h, face=-1, glass=GLASS, shutters=False, box_flowers=False, frame=TIMBER):
    """Window on a wall facing -y (face=-1) or +y (face=1) at plane y."""
    s = face
    box(xc - w / 2 - .1, y + s * .0, zc - h / 2 - .1, xc + w / 2 + .1, y + s * .03, zc + h / 2 + .1, frame)
    box(xc - w / 2, y + s * .03, zc - h / 2, xc + w / 2, y + s * .05, zc + h / 2, glass)
    box(xc - w / 2 - .1, y + s * .03, zc + h / 2, xc + w / 2 + .1, y + s * .1, zc + h / 2 + .1, frame)
    box(xc - w / 2 - .1, y + s * .03, zc - h / 2 - .1, xc - w / 2, y + s * .1, zc + h / 2, frame)
    box(xc + w / 2, y + s * .03, zc - h / 2 - .1, xc + w / 2 + .1, y + s * .1, zc + h / 2, frame)
    box(xc - .03, y + s * .05, zc - h / 2, xc + .03, y + s * .09, zc + h / 2, frame)
    box(xc - w / 2, y + s * .05, zc - .03, xc + w / 2, y + s * .09, zc + .03, frame)
    box(xc - w / 2 - .14, y + s * .02, zc - h / 2 - .16, xc + w / 2 + .14, y + s * .22, zc - h / 2 - .08, STONE_L)
    if shutters:
        for sx in (-1, 1):
            x0 = xc + sx * (w / 2 + .1)
            box(min(x0, x0 + sx * w * .45), y + s * .03, zc - h / 2, max(x0, x0 + sx * w * .45), y + s * .1, zc + h / 2, WOOD)
    if box_flowers:
        box(xc - w / 2 - .05, y + s * .05, zc - h / 2 - .45, xc + w / 2 + .05, y + s * .35, zc - h / 2 - .2, WOOD)
        for i in range(6):
            fx = xc - w / 2 + (i + .5) * w / 6
            sphere(fx, y + s * .2, zc - h / 2 - .15, .1, FLOWER if i % 2 else FLOWER2, sub=1)
            sphere(fx + .05, y + s * .22, zc - h / 2 - .2, .09, LEAF, sub=1)


def window_x(x, yc, zc, w, h, face=1, glass=GLASS, shutters=False, box_flowers=False, frame=TIMBER):
    """Window on a wall facing +x (face=1) at plane x."""
    s = face
    box(x + s * .0, yc - w / 2 - .1, zc - h / 2 - .1, x + s * .03, yc + w / 2 + .1, zc + h / 2 + .1, frame)
    box(x + s * .03, yc - w / 2, zc - h / 2, x + s * .05, yc + w / 2, zc + h / 2, glass)
    box(x + s * .03, yc - w / 2 - .1, zc + h / 2, x + s * .1, yc + w / 2 + .1, zc + h / 2 + .1, frame)
    box(x + s * .03, yc - w / 2 - .1, zc - h / 2 - .1, x + s * .1, yc - w / 2, zc + h / 2, frame)
    box(x + s * .03, yc + w / 2, zc - h / 2 - .1, x + s * .1, yc + w / 2 + .1, zc + h / 2, frame)
    box(x + s * .05, yc - .03, zc - h / 2, x + s * .09, yc + .03, zc + h / 2, frame)
    box(x + s * .05, yc - w / 2, zc - .03, x + s * .09, yc + w / 2, zc + .03, frame)
    box(x + s * .02, yc - w / 2 - .14, zc - h / 2 - .16, x + s * .22, yc + w / 2 + .14, zc - h / 2 - .08, STONE_L)
    if shutters:
        for sy in (-1, 1):
            y0 = yc + sy * (w / 2 + .1)
            box(x + s * .03, min(y0, y0 + sy * w * .45), zc - h / 2, x + s * .1, max(y0, y0 + sy * w * .45), zc + h / 2, WOOD)
    if box_flowers:
        box(x + s * .05, yc - w / 2 - .05, zc - h / 2 - .45, x + s * .35, yc + w / 2 + .05, zc - h / 2 - .2, WOOD)
        for i in range(6):
            fy = yc - w / 2 + (i + .5) * w / 6
            sphere(x + s * .2, fy, zc - h / 2 - .15, .1, FLOWER if i % 2 else FLOWER2, sub=1)


def timber_face_y(x0, x1, y, z0, z1, spacing=1.2, braces=True):
    """Half-timbering on a -y facing wall plane."""
    t = .16
    yy = y - .05
    beam((x0, yy, z0 + t / 2), (x1, yy, z0 + t / 2), t, TIMBER)
    beam((x0, yy, z1 - t / 2), (x1, yy, z1 - t / 2), t, TIMBER)
    n = max(2, int(round((x1 - x0) / spacing)))
    xs = [x0 + i * (x1 - x0) / n for i in range(n + 1)]
    for i, x in enumerate(xs):
        beam((x, yy, z0), (x, yy, z1), t, TIMBER)
        if braces and i < n and i % 2 == 0:
            beam((x, yy, z0), (xs[i + 1], yy, z1), t * .8, TIMBER)
        elif braces and i < n:
            beam((xs[i + 1], yy, z0), (x, yy, z1), t * .8, TIMBER)
    return xs


def timber_face_x(x, y0, y1, z0, z1, spacing=1.2, braces=True):
    t = .16
    xx = x + .05
    beam((xx, y0, z0 + t / 2), (xx, y1, z0 + t / 2), t, TIMBER)
    beam((xx, y0, z1 - t / 2), (xx, y1, z1 - t / 2), t, TIMBER)
    n = max(2, int(round((y1 - y0) / spacing)))
    ys = [y0 + i * (y1 - y0) / n for i in range(n + 1)]
    for i, y in enumerate(ys):
        beam((xx, y, z0), (xx, y, z1), t, TIMBER)
        if braces and i < n:
            if i % 2 == 0:
                beam((xx, y, z0), (xx, ys[i + 1], z1), t * .8, TIMBER)
            else:
                beam((xx, ys[i + 1], z0), (xx, y, z1), t * .8, TIMBER)
    return ys


def tiled_roof_x(x0, x1, y0, y1, z, rise, m, overhang=.5, row=.32):
    """Gable roof, ridge along x, built from overlapping tile courses (real geometry for shadows)."""
    yc = (y0 + y1) / 2
    half = (y1 - y0) / 2 + overhang
    slope_len = math.hypot(half, rise + overhang * rise / ((y1 - y0) / 2))
    ang = math.atan2(rise, (y1 - y0) / 2)
    n = int(slope_len / row) + 1
    for side in (-1, 1):
        for i in range(n):
            # distance from ridge along slope
            d = i * row
            yy = yc + side * d * math.cos(ang)
            zz = z + rise - d * math.sin(ang)
            L = (x1 - x0) / 2 + overhang
            o = box(-L, -row * .62, -.05, L, row * .62, .05, m)
            o.location = ((x0 + x1) / 2, yy, zz + .05)
            o.rotation_euler = (-side * ang + side * math.radians(4), 0, 0)
    # solid underlay so the courses never show gaps
    e = overhang
    yb0, yb1 = y0 - e, y1 + e
    zb = z - e * rise / ((y1 - y0) / 2)
    poly([(x0 - e, yb0, zb), (x1 + e, yb0, zb), (x1 + e, yc, z + rise), (x0 - e, yc, z + rise)], [(0, 1, 2, 3)], m)
    poly([(x0 - e, yc, z + rise), (x1 + e, yc, z + rise), (x1 + e, yb1, zb), (x0 - e, yb1, zb)], [(0, 1, 2, 3)], m)
    # ridge cap
    beam((x0 - overhang, yc, z + rise + .08), (x1 + overhang, yc, z + rise + .08), .22, m)
    # gable end walls (triangles) filled by caller


def gable_tri_x(x, y0, y1, z, rise, m):
    yc = (y0 + y1) / 2
    return poly([(x, y0, z), (x, y1, z), (x, yc, z + rise)], [(0, 1, 2)], m)


def lantern(x, y, z, bracket_dir=(0, -1), light=60):
    bx, by = bracket_dir
    beam((x - bx * .5, y - by * .5, z + .55), (x, y, z + .55), .05, IRON)
    beam((x - bx * .5, y - by * .5, z + .2), (x - bx * .1, y - by * .1, z + .55), .04, IRON)
    box(x - .14, y - .14, z - .2, x + .14, y + .14, z + .2, GLASS, bevel=.02)
    cyl(x, y, z + .2, z + .42, .2, IRON, verts=4, r2=.02)
    box(x - .16, y - .16, z - .26, x + .16, y + .16, z - .2, IRON)
    point_light(x, y + by * .1, z, light, (1.0, 0.55, 0.28), .12)


def tree(x, y, h=6.0, r=2.0, m=LEAF):
    cyl(x, y, 0, h * .55, .22, BARK, verts=10, r2=.14)
    for i in range(7):
        a = random.uniform(0, math.tau)
        rr = random.uniform(.2, .7) * r
        o = sphere(x + math.cos(a) * rr * .7, y + math.sin(a) * rr * .7, h * .55 + random.uniform(.3, 1.0) * r,
                   r * random.uniform(.55, .8), m, sub=3)
        md = o.modifiers.new("d", "DISPLACE")
        tx = bpy.data.textures.new("n", "CLOUDS")
        tx.noise_scale = .6
        md.texture = tx
        md.strength = .45


def street_lamp(x, y, light=120):
    cyl(x, y, 0, .25, .22, STONE_L, verts=8)
    cyl(x, y, .25, 3.4, .07, IRON, verts=8)
    beam((x, y, 3.3), (x + .45, y, 3.3), .06, IRON)
    box(x + .3, y - .16, 2.75, x + .62, y + .16, 3.15, GLASS, bevel=.02)
    cyl(x + .46, y, 3.15, 3.4, .24, IRON, verts=4, r2=.02)
    point_light(x + .46, y, 2.95, light, (1.0, 0.58, 0.3), .15)


def barrel(x, y, z=0, r=.35, h=.8):
    cyl(x, y, z, z + h, r, WOOD, verts=16)
    for zz in (z + .12, z + h - .12):
        cyl(x, y, zz - .03, zz + .03, r + .02, IRON, verts=16)


def crate(x, y, s=.6, rot=0.3, z=0.0):
    o = box(-s / 2, -s / 2, 0, s / 2, s / 2, s, WOOD, bevel=.02)
    o.rotation_euler = (0, 0, rot)
    o.location = (x, y, z)
    return o


# ---------------------------------------------------------------- houses
def house(ox, oy, w, d, floors, wall_mat, roof_mat, rise=3.0, jetty=.35, turret=False, main=False, seed=1):
    """A half-timbered fantasy townhouse. Front faces -y, side faces +x. Origin = footprint min corner."""
    rnd = random.Random(seed)
    gh = 3.0 if main else 2.6
    fh = 2.6 if main else 2.4
    x0, x1, y0, y1 = ox, ox + w, oy, oy + d
    # stone ground floor with plinth
    box(x0 - .1, y0 - .1, 0, x1 + .1, y1 + .1, .35, STONE_L, bevel=.03)
    box(x0, y0, .35, x1, y1, gh, STONE, bevel=.02)
    for xq in (x0, x1):
        for yq in (y0, y1):
            box(xq - .2, yq - .2, .35, xq + .2, yq + .2, gh, STONE_L, bevel=.03)
    z = gh
    fx0, fx1, fy0, fy1 = x0, x1, y0, y1
    face_floors = []
    for f in range(floors):
        fy0 -= jetty
        fx1 += jetty
        # jetty joists under overhang
        box(fx0, fy0, z - .18, fx1, fy1, z, TIMBER)
        for jx in [fx0 + .3 + i * .55 for i in range(int((fx1 - fx0 - .3) / .55) + 1)]:
            box(jx - .07, fy0 - .06, z - .3, jx + .07, fy0 + jetty + .1, z - .12, TIMBER)
        box(fx0, fy0, z, fx1, fy1, z + fh, wall_mat)
        xs = timber_face_y(fx0, fx1, fy0, z, z + fh, spacing=1.3)
        ys = timber_face_x(fx1, fy0, fy1, z, z + fh, spacing=1.3)
        face_floors.append((fx0, fx1, fy0, fy1, z, xs, ys))
        z += fh
    # windows on timbered floors, placed between posts
    for fi, (a0, a1, b0, b1, zf, xs, ys) in enumerate(face_floors):
        for i in range(len(xs) - 1):
            if i % 2 == 1 or len(xs) <= 3:
                xc = (xs[i] + xs[i + 1]) / 2
                g = GLASS_ROSE if (main and rnd.random() < .35) else (GLASS if rnd.random() < .8 else GLASS_DARK)
                window_y(xc, b0 - .06, zf + fh * .55, .62, .95, glass=g, shutters=not main and rnd.random() < .5,
                         box_flowers=main and fi == 0)
        for i in range(len(ys) - 1):
            if i % 2 == 1 or len(ys) <= 3:
                yc = (ys[i] + ys[i + 1]) / 2
                g = GLASS if rnd.random() < .75 else GLASS_DARK
                window_x(a1 + .06, yc, zf + fh * .55, .62, .95, glass=g, shutters=rnd.random() < .5)
    # roof
    rx0, rx1, ry0, ry1 = fx0, fx1, fy0, fy1
    tiled_roof_x(rx0, rx1, ry0, ry1, z, rise, roof_mat)
    gable_tri_x(rx1, ry0, ry1, z, rise, wall_mat)
    gable_tri_x(rx0, ry0, ry1, z, rise, wall_mat)
    yc = (ry0 + ry1) / 2
    # gable timber + small window
    beam((rx1 + .06, ry0, z + .08), (rx1 + .06, ry1, z + .08), .16, TIMBER)
    beam((rx1 + .06, ry0, z), (rx1 + .06, yc, z + rise), .16, TIMBER)
    beam((rx1 + .06, ry1, z), (rx1 + .06, yc, z + rise), .16, TIMBER)
    beam((rx1 + .06, yc, z), (rx1 + .06, yc, z + rise), .14, TIMBER)
    window_x(rx1 + .06, yc - .7, z + rise * .35, .45, .6)
    window_x(rx1 + .06, yc + .7, z + rise * .35, .45, .6, glass=GLASS_DARK)
    # chimney
    cx = rx0 + (rx1 - rx0) * rnd.uniform(.25, .4)
    box(cx - .35, yc + .2, z + rise * .4, cx + .35, yc + .9, z + rise + 1.1, STONE, bevel=.02)
    box(cx - .42, yc + .13, z + rise + 1.0, cx + .42, yc + .97, z + rise + 1.2, STONE_L)
    CHIMNEY_LOG.append((cx, yc + .55, z + rise + 1.2))  # smoke emitter (ambient_emitters.py)
    # ground floor door on front
    dx = x0 + w * (0.5 if main else rnd.uniform(.25, .4))
    dw = 1.5 if main else 1.0
    dh = 2.4 if main else 2.0
    box(dx - dw / 2 - .25, y0 - .15, .35, dx + dw / 2 + .25, y0 + .05, .35 + dh + .3, STONE_L, bevel=.04)
    box(dx - dw / 2, y0 - .2, .35, dx + dw / 2, y0 + .02, .35 + dh, WOOD)
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=dw / 2, depth=.24, location=(dx, y0 - .08, .35 + dh),
                                        rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, WOOD if not main else GLASS_ROSE)
    if main:
        for k in (-1, 1):
            box(dx + k * .02 - .02, y0 - .24, .35, dx + k * .02 + .02, y0 - .2, .35 + dh, TIMBER)
    # ground floor windows
    for k, xc in enumerate([x0 + w * .15, x0 + w * .85] if main else [x0 + w * .75]):
        window_y(xc, y0 - .05, 1.7, 1.0 if main else .7, 1.2 if main else .9,
                 glass=GLASS if not main else GLASS_ROSE, frame=TIMBER)
    window_x(x1 + .05, y0 + d * .5, 1.7, .9, 1.0)
    return z + rise, (fx0, fx1, fy0, fy1, z)




# ================================================================ extra parts (fantasy kit)
MAGIC = mat_basic("magic", (0.3, 0.6, 1.0), rough=0.2, emit=(0.35, 0.65, 1.0), emit_strength=6.0)
MAGIC_V = mat_basic("magic_v", (0.6, 0.3, 1.0), rough=0.2, emit=(0.65, 0.3, 1.0), emit_strength=6.0)
MAGIC_G = mat_basic("magic_g", (0.3, 1.0, 0.5), rough=0.2, emit=(0.3, 1.0, 0.45), emit_strength=5.0)
COPPER = mat_textured("copper", "plaster", (0.12, 0.42, 0.36), (0.07, 0.3, 0.26), scale=2, rough=0.5, bump=0.2)
MARBLE = mat_textured("marble", "plaster", (0.82, 0.8, 0.76), (0.68, 0.66, 0.62), scale=1.5, rough=0.35, bump=0.05)
DARKSTONE = mat_textured("darkstone", "stone", (0.16, 0.15, 0.16), (0.1, 0.095, 0.1), bump=0.7)
SAND = mat_textured("sand", "plaster", (0.62, 0.5, 0.33), (0.5, 0.4, 0.26), scale=1, bump=0.2)
CLOTH_BLUE = mat_basic("cloth_blue", (0.12, 0.2, 0.45), rough=0.9)
CLOTH_GOLD = mat_basic("cloth_gold", (0.75, 0.5, 0.12), rough=0.8)
CLOTH_GREEN = mat_basic("cloth_green", (0.08, 0.3, 0.15), rough=0.9)
CLOTH_PURPLE = mat_basic("cloth_purple", (0.3, 0.08, 0.4), rough=0.9)
CLOTH_WHITE = mat_basic("cloth_white", (0.75, 0.72, 0.66), rough=0.9)
GLASS_RED = mat_basic("glass_red", (0.5, 0.12, 0.05), rough=0.3, emit=(1.0, 0.25, 0.08), emit_strength=1.4)


def arch_opening(xc, y, z0, w, h, m=STONE_L, inner=GLASS_DARK, depth=.3, face=-1, axis="y"):
    """Round-arched opening with voussoirs on a wall plane. axis='y' -> wall facing -y at plane y; 'x' -> facing +x at plane x."""
    r = w / 2
    zs = z0 + h - r
    def place(o, u, v, rotz=0.0):
        if axis == "y":
            o.location = (xc + u, y + face * .08, v)
            o.rotation_euler = (0, rotz, 0)
        else:
            o.location = (y + face * .08, xc + u, v)
            o.rotation_euler = (rotz, 0, 0)
    # recess
    if axis == "y":
        box(xc - r, y + face * .02, z0, xc + r, y + face * .06, zs, inner)
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=r, depth=.04, location=(xc, y + face * .04, zs), rotation=(math.pi / 2, 0, 0))
    else:
        box(y + face * .02, xc - r, z0, y + face * .06, xc + r, zs, inner)
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=r, depth=.04, location=(y + face * .04, xc, zs), rotation=(0, math.pi / 2, 0))
    link(bpy.context.object, inner)
    # jambs
    for s in (-1, 1):
        o = box(-.12, -.1, 0, .12, .1, zs - z0, m)
        place(o, s * (r + .12), z0)
    # voussoirs
    n = 9
    for i in range(n):
        a = math.pi * (i + .5) / n
        o = box(-.13, -.11, -.09, .13, .11, .09, m)
        u, v = math.cos(a) * (r + .12), zs + math.sin(a) * (r + .12)
        place(o, u, v, rotz=(-1 if axis == "y" else 1) * (math.pi / 2 - a))


def crenellate(x0, y0, x1, y1, z, m=STONE_L, step=1.0, size=.55, h=.7):
    """Merlons along the perimeter of a rectangle at height z."""
    for x in [x0 + step / 2 + i * step for i in range(int((x1 - x0) / step))]:
        for y in (y0, y1):
            box(x - size / 2, y - .25, z, x + size / 2, y + .25, z + h, m, bevel=.02)
    for y in [y0 + step / 2 + i * step for i in range(int((y1 - y0) / step))]:
        for x in (x0, x1):
            box(x - .25, y - size / 2, z, x + .25, y + size / 2, z + h, m, bevel=.02)


def crenel_ring(x, y, r, z, m=STONE_L, n=14):
    for k in range(n):
        a = k / n * math.tau
        o = box(-.3, -.22, 0, .3, .22, .75, m, bevel=.02)
        o.location = (x + math.cos(a) * r, y + math.sin(a) * r, z)
        o.rotation_euler = (0, 0, a + math.pi / 2)


def round_tower(x, y, r, h, wall=STONE, roof=ROOF_SLATE, cone=4.0, windows=GLASS, crenel=False, nwin=3, finial=GOLD, pennant=None):
    cyl(x, y, 0, h, r, wall, verts=40)
    cyl(x, y, h, h + .3, r + .2, STONE_L, verts=40)
    for zc in [h * (k + 1) / (nwin + 1) for k in range(nwin)]:
        for a in (-math.pi * .45, -math.pi * .1, math.pi * .2):
            wx, wy = x + math.cos(a) * r, y + math.sin(a) * r
            o = box(-.22, -.08, -.4, .22, .08, .4, windows)
            o.location = (wx, wy, zc)
            o.rotation_euler = (0, 0, a + math.pi / 2)
            f = box(-.3, -.06, -.5, .3, .06, .5, STONE_L)
            f.location = (wx - math.cos(a) * .03, wy - math.sin(a) * .03, zc)
            f.rotation_euler = (0, 0, a + math.pi / 2)
    top = h + .3
    if crenel:
        crenel_ring(x, y, r + .05, top)
        top += .2
    if roof is not None:
        cyl(x, y, top, top + cone, r + .45, roof, verts=40, r2=.03)
        cyl(x, y, top + cone - .1, top + cone + .8, .05, finial, verts=8)
        sphere(x, y, top + cone + .4, .14, finial)
        if pennant is not None:
            zt = top + cone + .8
            poly([(x, y, zt), (x + 1.3, y - .25, zt - .2), (x, y, zt - .45)], [(0, 1, 2)], pennant)
    return top


def onion_dome(x, y, z, r, m=COPPER, finial=GOLD):
    cyl(x, y, z, z + .3, r * .9, STONE_L, verts=32)
    sphere(x, y, z + .3 + r * .8, r, m, sub=3, scale=(1, 1, 1.05))
    cyl(x, y, z + .3 + r * 1.5, z + .3 + r * 2.5, r * .45, m, verts=24, r2=.02)
    cyl(x, y, z + .3 + r * 2.4, z + .3 + r * 2.9, .04, finial, verts=8)
    sphere(x, y, z + .3 + r * 2.7, .1, finial)


def dome(x, y, z, r, m=COPPER, drum=STONE_L, drum_h=.8, lantern_top=True):
    cyl(x, y, z, z + drum_h, r * 1.02, drum, verts=40)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=20, radius=r, location=(x, y, z + drum_h))
    o = bpy.context.object
    bpy.ops.object.shade_smooth()
    link(o, m)
    if lantern_top:
        cyl(x, y, z + drum_h + r - .05, z + drum_h + r + .6, r * .18, drum, verts=16)
        cyl(x, y, z + drum_h + r + .6, z + drum_h + r + 1.2, r * .22, m, verts=16, r2=.02)
        sphere(x, y, z + drum_h + r + 1.25, .12, GOLD)


def pyramid_roof(x0, y0, x1, y1, z, h, m):
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    o = .35
    v = [(x0 - o, y0 - o, z), (x1 + o, y0 - o, z), (x1 + o, y1 + o, z), (x0 - o, y1 + o, z), (cx, cy, z + h)]
    poly(v, [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], m)
    cyl(cx, cy, z + h - .1, z + h + .7, .04, GOLD, verts=8)
    sphere(cx, cy, z + h + .4, .12, GOLD)


def torch(x, y, z, light=50, color=(1.0, 0.5, 0.18)):
    cyl(x, y, z - .5, z, .05, IRON, verts=6)
    cyl(x, y, z, z + .18, .11, IRON, verts=8, r2=.14)
    o = sphere(x, y, z + .3, .12, FLAME, sub=2, scale=(1, 1, 1.6))
    point_light(x, y, z + .45, light, color, .1)


def brazier(x, y, light=80):
    cyl(x, y, 0, .9, .08, IRON, verts=6)
    cyl(x, y, .9, 1.2, .2, IRON, verts=12, r2=.38)
    sphere(x, y, 1.3, .24, FLAME, sub=2, scale=(1, 1, 1.4))
    point_light(x, y, 1.6, light, (1.0, 0.5, 0.18), .15)


def banner_pole(x, y, h, cloth, top=GOLD, w=.6, l=2.0):
    cyl(x, y, 0, h, .06, WOOD, verts=8)
    sphere(x, y, h + .1, .12, top)
    box(x, y - .03, h - .2 - l, x + w, y + .03, h - .2, cloth)
    poly([(x, y - .03, h - .2 - l), (x + w, y - .03, h - .2 - l), (x + w / 2, y - .03, h - .2 - l - .4)], [(0, 1, 2)], cloth)


def wall_banner_y(x, y, z_top, cloth, w=.7, l=2.4, trim=GOLD, emblem=None):
    box(x - w / 2, y - .05, z_top - l, x + w / 2, y, z_top, cloth)
    box(x - w / 2 - .03, y - .07, z_top - .1, x + w / 2 + .03, y - .01, z_top, trim)
    poly([(x - w / 2, y - .05, z_top - l), (x + w / 2, y - .05, z_top - l), (x, y - .05, z_top - l - .4)], [(0, 1, 2)], cloth)
    if emblem is not None:
        sphere(x, y - .08, z_top - l * .4, .16, emblem, sub=2, scale=(1, .3, 1))


def crystal(x, y, z, s=.5, m=MAGIC, light=150, color=(0.4, 0.65, 1.0)):
    bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=s * .55, radius2=0, depth=s * 1.4, location=(x, y, z + s * .7))
    link(bpy.context.object, m)
    bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=s * .55, radius2=0, depth=s * .7, location=(x, y, z - s * .35), rotation=(math.pi, 0, 0))
    link(bpy.context.object, m)
    point_light(x, y, z + s * .5, light, color, .2)


def tiled_roof_y(x0, x1, y0, y1, z, rise, m, overhang=.5, row=.32):
    """Gable roof with ridge along y (gable faces -y and +y)."""
    xc = (x0 + x1) / 2
    half = (x1 - x0) / 2
    ang = math.atan2(rise, half)
    slope_len = math.hypot(half + overhang, rise + overhang * rise / half)
    n = int(slope_len / row) + 1
    for side in (-1, 1):
        for i in range(n):
            d = i * row
            xx = xc + side * d * math.cos(ang)
            zz = z + rise - d * math.sin(ang)
            L = (y1 - y0) / 2 + overhang
            o = box(-row * .62, -L, -.05, row * .62, L, .05, m)
            o.location = (xx, (y0 + y1) / 2, zz + .05)
            o.rotation_euler = (0, side * ang - side * math.radians(4), 0)
    e = overhang
    zb = z - e * rise / half
    poly([(x0 - e, y0 - e, zb), (xc, y0 - e, z + rise), (xc, y1 + e, z + rise), (x0 - e, y1 + e, zb)], [(0, 1, 2, 3)], m)
    poly([(xc, y0 - e, z + rise), (x1 + e, y0 - e, zb), (x1 + e, y1 + e, zb), (xc, y1 + e, z + rise)], [(0, 1, 2, 3)], m)
    beam((xc, y0 - overhang, z + rise + .08), (xc, y1 + overhang, z + rise + .08), .22, m)


def gable_tri_y(y, x0, x1, z, rise, m):
    xc = (x0 + x1) / 2
    return poly([(x0, y, z), (x1, y, z), (xc, y, z + rise)], [(0, 1, 2)], m)


def hedge(x0, y0, x1, y1, h=.8):
    box(x0, y0, 0, x1, y1, h, LEAF2, bevel=.15)


def fountain(x, y, r=1.4, m=MARBLE):
    cyl(x, y, 0, .5, r, m, verts=32)
    cyl(x, y, .45, .52, r - .15, mat_basic("water2", (0.1, 0.25, 0.35), rough=.05, emit=(0.2, 0.5, 0.7), emit_strength=.4), verts=32)
    cyl(x, y, .5, 1.4, .18, m, verts=16)
    cyl(x, y, 1.4, 1.55, .6, m, verts=24)
    crystal(x, y, 1.9, .35, MAGIC, light=60)


# ================================================================ render setup
PX_PER_M = 40.0  # 100 % LOD scale, identical for every sprite


def setup_render(out, samples=64, mode="sprite", margin=2.0, fit_points=None, px_per_m=None):
    S = bpy.context.scene
    world = bpy.data.worlds.new("w")
    S.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.05, 0.05, 0.12, 1)
    bg.inputs["Strength"].default_value = 2.2
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy = 2.6
    sun.color = (1.0, 0.62, 0.45)
    sun.angle = math.radians(3)
    so = bpy.data.objects.new("sun", sun)
    so.rotation_euler = (math.radians(40 if mode in ("sprite", "map") else 68), 0, math.radians(-35))
    COL.objects.link(so)
    fill = bpy.data.lights.new("fill", "SUN")
    fill.energy = 0.5
    fill.color = (0.45, 0.55, 1.0)
    fo = bpy.data.objects.new("fill", fill)
    fo.rotation_euler = (math.radians(50), 0, math.radians(150))
    COL.objects.link(fo)
    if mode in ("sprite", "map"):  # one cast shadow only, so sprites sit cleanly on any terrain
        for attr in ("use_shadow",):
            if hasattr(fill, attr):
                setattr(fill, attr, False)
        try:
            fill.cycles.cast_shadow = False
        except Exception:
            pass
    bpy.context.view_layer.update()
    sun_dir = (so.matrix_world.to_3x3() @ Vector((0, 0, -1))).normalized()

    cam = bpy.data.cameras.new("cam")
    cam.type = "ORTHO"
    co = bpy.data.objects.new("cam", cam)
    COL.objects.link(co)
    S.camera = co
    co.rotation_euler = (math.radians(60), 0, math.radians(45))
    R = co.rotation_euler.to_matrix()
    Rinv = R.transposed()
    # fit camera to all mesh geometry
    xs, ys, zs = [], [], []
    pts = [Vector(p) for p in fit_points] if fit_points else []
    for o in ([] if fit_points else S.objects):
        if o.type != "MESH" or o.name.startswith("shadowcatcher"):
            continue
        for c in o.bound_box:
            w = o.matrix_world @ Vector(c)
            pts.append(w)
            if mode == "sprite" and w.z > 0.05 and sun_dir.z < -1e-3:
                # include where this corner's shadow lands so cast shadows are never clipped
                pts.append(w + sun_dir * (-w.z / sun_dir.z))
    loc = [Rinv @ p for p in pts]
    minx, maxx = min(p.x for p in loc), max(p.x for p in loc)
    miny, maxy = min(p.y for p in loc), max(p.y for p in loc)
    w_m, h_m = maxx - minx + 2 * margin, maxy - miny + 2 * margin
    PX = px_per_m or PX_PER_M
    W = int(math.ceil(w_m * PX / 16) * 16)
    H = int(math.ceil(h_m * PX / 16) * 16)
    center_local = Vector(((minx + maxx) / 2, (miny + maxy) / 2, 0))
    center = R @ center_local
    dirv = R @ Vector((0, 0, 1))
    co.location = center + dirv * (600 if mode == "map" else 120)
    cam.ortho_scale = max(W, H) / PX
    cam.clip_end = 1500 if mode == "map" else 400
    S.render.resolution_x = W
    S.render.resolution_y = H
    if mode == "sprite":
        bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, 0.001))
        sc = bpy.context.object
        sc.name = "shadowcatcher"
        sc.is_shadow_catcher = True
    S.render.engine = "CYCLES"
    S.cycles.device = "CPU"
    S.cycles.samples = samples
    S.cycles.use_denoising = True
    S.cycles.max_bounces = 6
    S.render.film_transparent = mode != "map"
    S.view_settings.view_transform = "AgX"
    try:
        S.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass
    S.view_settings.exposure = 0.9
    S.render.filepath = out
    # anchor: pixel position of world origin (plot centre on the ground), for placing the sprite on the map
    o_loc = Rinv @ Vector((0, 0, 0))
    ax = (o_loc.x - center_local.x) * PX + W / 2
    ay = H / 2 - (o_loc.y - center_local.y) * PX
    import json
    with open(os.path.splitext(out)[0] + ".json", "w") as fh:
        json.dump({"width": W, "height": H, "px_per_m": PX, "anchor_px": [round(ax, 1), round(ay, 1)],
                   "center_local": [center_local.x, center_local.y],
                   "camera": {"type": "ortho", "rot_deg": [60, 0, 45]}, "sun_rot_deg": [40, 0, -35]}, fh, indent=1)
    return W, H


def render():
    t = time.time()
    bpy.ops.render.render(write_still=True)
    print("render seconds", round(time.time() - t, 1), "objects", len(bpy.data.objects),
          "size", bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y)


def ellipse_ring(cx, cy, ri, ro, z0, z1, m, aspect=.78, n=72, name="ring"):
    """Elliptical annulus extruded from z0 to z1 (outer radius ro, inner ri; y radii scaled by aspect)."""
    vs, fs = [], []
    for i in range(n):
        a = i / n * math.tau
        c, s_ = math.cos(a), math.sin(a)
        vs += [(cx + c * ro, cy + s_ * ro * aspect, z0), (cx + c * ro, cy + s_ * ro * aspect, z1),
               (cx + c * ri, cy + s_ * ri * aspect, z1), (cx + c * ri, cy + s_ * ri * aspect, z0)]
    for i in range(n):
        j = (i + 1) % n
        a, b = 4 * i, 4 * j
        fs += [(a, b, b + 1, a + 1), (a + 1, b + 1, b + 2, a + 2), (a + 2, b + 2, b + 3, a + 3), (a + 3, b + 3, b, a)]
    o = poly(vs, fs, m, name)
    return o


# ================================================================ purpose props (prison, market, studio, clinic, shop)
from contextlib import contextmanager
from mathutils import Matrix

STRAW = mat_textured("straw", "wood", (0.62, 0.48, 0.2), (0.45, 0.33, 0.12), scale=3, bump=0.4)
LACQUER = mat_basic("lacquer", (0.03, 0.03, 0.035), rough=0.25, metal=0.3)
WHITE_PLASTER = mat_textured("white_plaster", "plaster", (0.82, 0.8, 0.74), (0.7, 0.68, 0.62), bump=0.12)
LINEN = mat_basic("linen", (0.85, 0.84, 0.8), rough=0.95)
PAPER = mat_basic("paper", (0.8, 0.72, 0.55), rough=0.9)
CHALK = mat_basic("chalk", (0.9, 0.9, 0.85), rough=0.9)
GREEN_GLOW = mat_basic("green_glow", (0.1, 0.8, 0.35), rough=0.3, emit=(0.15, 1.0, 0.4), emit_strength=4.0)
WATER_G = mat_basic("water_g", (0.05, 0.4, 0.25), rough=0.05, emit=(0.2, 1.0, 0.55), emit_strength=1.5)
LAMP_W = mat_basic("lamp_w", (1, .95, .85), emit=(1, .92, .78), emit_strength=12.0)


@contextmanager
def rotated(pivot, angle):
    """Everything created inside the block is rotated about the vertical axis through pivot."""
    before = set(o.name for o in bpy.data.objects)
    yield
    px, py = pivot[0], pivot[1]
    M = Matrix.Translation((px, py, 0)) @ Matrix.Rotation(angle, 4, "Z") @ Matrix.Translation((-px, -py, 0))
    for o in bpy.data.objects:
        if o.name not in before and o.parent is None:
            o.matrix_world = M @ o.matrix_world


def bars_y(x0, x1, y, z0, z1, step=.22, t=.045, m=IRON, bands=True):
    n = max(1, int(round((x1 - x0) / step)))
    for k in range(n + 1):
        x = x0 + k * (x1 - x0) / n
        beam((x, y, z0), (x, y, z1), t, m)
    if bands:
        for z in (z0, z1):
            beam((x0, y, z), (x1, y, z), t * 1.7, m)


def bars_x(x, y0, y1, z0, z1, step=.22, t=.045, m=IRON, bands=True):
    n = max(1, int(round((y1 - y0) / step)))
    for k in range(n + 1):
        y = y0 + k * (y1 - y0) / n
        beam((x, y, z0), (x, y, z1), t, m)
    if bands:
        for z in (z0, z1):
            beam((x, y0, z), (x, y1, z), t * 1.7, m)


def wheel_y(x, y, r, z=None, m=WOOD):
    """Spoked wheel in the xz plane (axle along y)."""
    z = r if z is None else z
    bpy.ops.mesh.primitive_torus_add(major_radius=r - .06, minor_radius=.07, location=(x, y, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, m)
    for k in range(6):
        a = k / 6 * math.pi
        beam((x - math.cos(a) * (r - .08), y, z - math.sin(a) * (r - .08)), (x + math.cos(a) * (r - .08), y, z + math.sin(a) * (r - .08)), .05, m)
    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=.1, depth=.2, location=(x, y, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, IRON)


def cage(x0, y0, x1, y1, h=2.1, base=.3, wheels=False, roof=WOOD, lock=True):
    if wheels:
        for wx in (x0 + .5, x1 - .5):
            wheel_y(wx, y0 - .1, .55)
            wheel_y(wx, y1 + .1, .55)
        base = .75
        beam((x0 - .1, (y0 + y1) / 2 - .35, base - .05), (x0 - 1.8, (y0 + y1) / 2 - .2, .35), .09, WOOD)
        beam((x0 - .1, (y0 + y1) / 2 + .35, base - .05), (x0 - 1.8, (y0 + y1) / 2 + .2, .35), .09, WOOD)
    else:
        box(x0, y0, 0, x1, y1, base - .12, STONE_L, bevel=.03)
    box(x0, y0, base - .12, x1, y1, base, WOOD)
    box(x0 + .1, y0 + .1, base, x1 - .1, y1 - .1, base + .1, STRAW)
    for (px, py) in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        box(px - .08, py - .08, base, px + .08, py + .08, base + h, WOOD)
    bars_y(x0, x1, y0, base, base + h, step=.2)
    bars_y(x0, x1, y1, base, base + h, step=.2)
    bars_x(x0, y0, y1, base, base + h, step=.2)
    bars_x(x1, y0, y1, base, base + h, step=.2)
    box(x0 - .12, y0 - .12, base + h, x1 + .12, y1 + .12, base + h + .14, roof, bevel=.02)
    if lock:
        box((x0 + x1) / 2 - .12, y0 - .1, base + h * .5 - .14, (x0 + x1) / 2 + .12, y0 - .04, base + h * .5 + .12, GOLD)


def chain(p, q, links=10, sag=.3, r=.07, m=IRON):
    p, q = Vector(p), Vector(q)
    for i in range(links + 1):
        u = i / links
        pos = p + (q - p) * u
        pos.z -= sag * 4 * u * (1 - u)
        d = (q - p).normalized()
        yaw = math.atan2(d.y, d.x)
        bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=r * .32, major_segments=10, minor_segments=6,
                                         location=pos, rotation=((math.pi / 2) * (i % 2), 0, yaw))
        link(bpy.context.object, m)


def shackles_emblem_y(x, y, z, s=.5, m=IRON):
    """Two linked shackle rings on a wall/sign plane facing -y."""
    for dx in (-.32, .32):
        bpy.ops.mesh.primitive_torus_add(major_radius=s * .45, minor_radius=s * .1, location=(x + dx * s, y, z), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, m)
    chain((x - .05, y - .05, z - s * .1), (x + .05, y - .05, z - s * .1), links=1, sag=0, r=s * .16, m=m)


def pillory(x, y):
    box(x - 1.2, y - .8, 0, x + 1.2, y + .8, .35, WOOD, bevel=.02)
    for s in (-1, 1):
        box(x + s * .95 - .1, y - .1, .35, x + s * .95 + .1, y + .1, 2.4, WOOD)
    box(x - 1.1, y - .09, 1.45, x + 1.1, y + .09, 1.95, WOOD, bevel=.02)
    for (dx, r) in ((-.5, .09), (0, .15), (.5, .09)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=r, depth=.22, location=(x + dx, y, 1.7), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, GLASS_DARK)
    box(x - 1.15, y - .3, 2.4, x + 1.15, y + .3, 2.55, WOOD)
    for i in range(3):
        box(x - .6, y - 1.3 + i * .17, 0, x + .6, y - .8, .12 * (i + 1), WOOD)


def bed(x0, y0, x1, y1, blanket=CLOTH, z=0.0):
    """Bed with head at y1 (back)."""
    for (px, py) in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        box(px - .05, py - .05, z, px + .05, py + .05, z + (.75 if py == y1 else .5), WOOD)
    box(x0, y0, z + .3, x1, y1, z + .45, WOOD)
    box(x0 + .03, y0 + .03, z + .45, x1 - .03, y1 - .03, z + .6, LINEN, bevel=.04)
    box(x0 + .01, y0 - .02, z + .5, x1 - .01, y0 + (y1 - y0) * .62, z + .64, blanket, bevel=.03)
    box(x0 + .12, y1 - .42, z + .6, x1 - .12, y1 - .08, z + .75, LINEN, bevel=.06)


def cross_y(x, y, z, s=1.0, m=None, depth=.18):
    """Plus-shaped sign on a plane facing -y, centered at (x, z)."""
    m = m or GREEN_GLOW
    a, b = s * .5, s * .17
    box(x - a, y - depth, z - b, x + a, y, z + b, m, bevel=.02)
    box(x - b, y - depth, z - a, x + b, y, z + a, m, bevel=.02)


def stall(x0, y0, x1, y1, c1, c2, h=2.4):
    """Market stall facing -y: counter, posts, striped sloped awning."""
    box(x0, y0, 0, x1, y0 + .7, .95, WOOD, bevel=.02)
    box(x0 - .05, y0 - .05, .95, x1 + .05, y0 + .75, 1.02, WOOD)
    for (px, py) in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        box(px - .06, py - .06, 0, px + .06, py + .06, h + (.4 if py == y1 else 0), WOOD)
    n = 8
    for k in range(n):
        xa = x0 - .1 + k * (x1 - x0 + .2) / n
        xb = xa + (x1 - x0 + .2) / n
        poly([(xa, y0 - .5, h - .1), (xb, y0 - .5, h - .1), (xb, y1 + .1, h + .45), (xa, y1 + .1, h + .45)], [(0, 1, 2, 3)], c1 if k % 2 else c2)
        sphere((xa + xb) / 2, y0 - .52, h - .14, .17, c1 if k % 2 else c2, sub=2, scale=(1.3, .3, .8))


def film_camera(x, y, z, s=1.0, lens=None):
    """Classic film camera, two reels on top, lens pointing -y. Base at height z."""
    lens = lens or MAGIC_V
    box(x - .42 * s, y - .4 * s, z, x + .42 * s, y + .5 * s, z + .75 * s, LACQUER, bevel=.04 * s)
    box(x - .44 * s, y - .42 * s, z + .7 * s, x + .44 * s, y + .52 * s, z + .75 * s, GOLD)
    for (dy, rr) in ((-.15, .5), (.55, .45)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=rr * s, depth=.12 * s, location=(x, y + dy * s, z + (.82 + rr) * s), rotation=(0, math.pi / 2, 0))
        link(bpy.context.object, LACQUER)
        bpy.ops.mesh.primitive_torus_add(major_radius=rr * s, minor_radius=.035 * s, location=(x, y + dy * s, z + (.82 + rr) * s), rotation=(0, math.pi / 2, 0))
        link(bpy.context.object, GOLD)
        for k in range(3):
            a = k / 3 * math.tau + .4
            bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=rr * .22 * s, depth=.14 * s,
                                                location=(x, y + dy * s + math.cos(a) * rr * .55 * s, z + (.82 + rr) * s + math.sin(a) * rr * .55 * s), rotation=(0, math.pi / 2, 0))
            link(bpy.context.object, GOLD)
    bpy.ops.mesh.primitive_cone_add(vertices=24, radius1=.22 * s, radius2=.3 * s, depth=.55 * s, location=(x, y - .65 * s, z + .4 * s), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, LACQUER)
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=.26 * s, depth=.04 * s, location=(x, y - .93 * s, z + .4 * s), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, lens)
    bpy.ops.mesh.primitive_torus_add(major_radius=.3 * s, minor_radius=.03 * s, location=(x, y - .93 * s, z + .4 * s), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, GOLD)
    beam((x + .42 * s, y + .1 * s, z + .4 * s), (x + .62 * s, y + .1 * s, z + .4 * s), .05 * s, GOLD)
    beam((x + .62 * s, y + .1 * s, z + .4 * s), (x + .62 * s, y + .1 * s, z + .15 * s), .05 * s, GOLD)
    point_light(x, y - 1.2 * s, z + .4 * s, 40 * s, (0.7, 0.35, 1.0), .2)


def stage_light(x, y, h, tilt=.35, energy=500):
    """Studio lamp on a tripod, pointing -y and tilted down by `tilt` rad. Rotate with `rotated`."""
    for k in range(3):
        a = k / 3 * math.tau + math.pi / 2
        beam((x, y, h * .45), (x + math.cos(a) * .7, y + math.sin(a) * .7, 0), .06, IRON)
    cyl(x, y, h * .45, h - .3, .05, IRON, verts=8)
    beam((x - .45, y, h - .3), (x + .45, y, h - .3), .06, IRON)
    for sx in (-.45, .45):
        beam((x + sx, y, h - .3), (x + sx, y, h), .05, IRON)
    d = Vector((0, -math.cos(tilt), -math.sin(tilt)))
    th = math.pi / 2 + tilt
    bpy.ops.mesh.primitive_cone_add(vertices=24, radius1=.28, radius2=.4, depth=.75, location=(x, y, h), rotation=(th, 0, 0))
    link(bpy.context.object, LACQUER)
    c = Vector((x, y, h)) + d * .38
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=.37, depth=.03, location=c, rotation=(th, 0, 0))
    link(bpy.context.object, LAMP_W)
    ld = bpy.data.lights.new("spot", "SPOT")
    ld.energy = energy
    ld.color = (1.0, 0.9, 0.75)
    ld.spot_size = math.radians(45)
    ld.spot_blend = .4
    ld.shadow_soft_size = .3
    so = bpy.data.objects.new("spot", ld)
    so.location = c + d * .05
    so.rotation_mode = "QUATERNION"
    so.rotation_quaternion = Vector((0, 0, -1)).rotation_difference(d)
    COL.objects.link(so)


def clapperboard(x, y, z, s=1.0):
    """Big clapperboard sign facing -y, bottom-left corner near (x, z)."""
    box(x, y - .12 * s, z, x + 2.4 * s, y, z + 1.7 * s, LACQUER, bevel=.03)
    for k in range(3):
        box(x + .2 * s, y - .14 * s, z + (.35 + k * .42) * s, x + 2.2 * s, y - .12 * s, z + (.42 + k * .42) * s, CHALK)
    # hinged clapper stick, opened upward
    h0 = z + 1.75 * s
    box(x, y - .12 * s, h0, x + 2.4 * s, y, h0 + .35 * s, CHALK, bevel=.02)
    for k in range(5):
        xa = x + (.1 + k * .48) * s
        poly([(xa, y - .13 * s, h0), (xa + .24 * s, y - .13 * s, h0), (xa + .42 * s, y - .13 * s, h0 + .35 * s), (xa + .18 * s, y - .13 * s, h0 + .35 * s)], [(0, 1, 2, 3)], LACQUER)
    stick = box(0, -.12 * s, 0, 2.4 * s, 0, .35 * s, CHALK, bevel=.02)
    stick.rotation_euler = (0, -math.radians(22), 0)
    stick.location = (x, y, h0 + .42 * s)
    for k in range(5):
        st = box((.1 + k * .48) * s, -.14 * s, 0, (.32 + k * .48) * s, -.12 * s, .35 * s, LACQUER)
        st.rotation_euler = (0, -math.radians(22), 0)
        st.location = (x, y - .005, h0 + .42 * s)


def film_reel_y(x, y, z, r=1.0, m=GOLD):
    bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=r, depth=.12, location=(x, y - .06, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, LACQUER)
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=.07, location=(x, y - .1, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, m)
    for k in range(5):
        a = k / 5 * math.tau + .3
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=r * .22, depth=.05, location=(x + math.cos(a) * r * .55, y - .13, z + math.sin(a) * r * .55), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, m)
    bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=r * .12, depth=.05, location=(x, y - .13, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, m)


def film_strip_x(x, y0, y1, zc, h=1.3, glow=None):
    """Film strip running along a wall facing +x."""
    glow = glow or mat_basic("frame_glow", (0.9, 0.6, 0.4), emit=(1.0, 0.65, 0.4), emit_strength=2.0)
    box(x, y0, zc - h / 2, x + .1, y1, zc + h / 2, LACQUER)
    n = int((y1 - y0) / .32)
    for k in range(n):
        yy = y0 + .12 + k * .32
        for zz in (zc + h / 2 - .2, zc - h / 2 + .08):
            box(x + .1, yy, zz, x + .12, yy + .14, zz + .12, CHALK)
    nf = int((y1 - y0) / 1.2)
    for k in range(nf):
        yy = y0 + .15 + k * (y1 - y0) / nf
        box(x + .1, yy, zc - h / 2 + .3, x + .13, yy + (y1 - y0) / nf - .3, zc + h / 2 - .32, glow)


def potion(x, y, z, r, m):
    sphere(x, y, z + r, r, m, sub=2)
    cyl(x, y, z + r * 1.7, z + r * 2.5, r * .35, m, verts=8)
    cyl(x, y, z + r * 2.5, z + r * 2.75, r * .4, WOOD, verts=8)


def sword(x, y, z, m=IRON, angle=0.0):
    beam((x, y, z), (x, y, z + 1.05), .06, mat_basic("steel", (0.7, 0.72, 0.75), rough=.25, metal=1))
    beam((x - .18, y, z + .02), (x + .18, y, z + .02), .06, GOLD)
    beam((x, y, z + .02), (x, y, z - .28), .05, WOOD)
    sphere(x, y, z - .3, .05, GOLD)


def shield_x(x, y, z, r=.5, m=CLOTH_BLUE):
    bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=r, depth=.06, location=(x + .04, y, z), rotation=(0, math.pi / 2, 0))
    link(bpy.context.object, m)
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=.04, location=(x + .07, y, z), rotation=(0, math.pi / 2, 0))
    link(bpy.context.object, GOLD)
    sphere(x + .1, y, z, r * .22, GOLD, sub=2, scale=(.6, 1, 1))


def armor_stand(x, y, m=None):
    m = m or mat_basic("steel2", (0.55, 0.57, 0.6), rough=.3, metal=1)
    cyl(x, y, 0, .08, .3, WOOD, verts=12)
    cyl(x, y, .08, 1.0, .05, WOOD, verts=8)
    sphere(x, y, 1.35, .36, m, sub=3, scale=(1, .75, 1.15))
    sphere(x, y, 1.62, .4, m, sub=2, scale=(1.25, .7, .35))
    sphere(x, y, 2.05, .17, m, sub=3, scale=(1, 1, 1.15))
    box(x - .04, y - .19, 2.05, x + .04, y - .14, 2.25, m)
    cyl(x, y, 2.2, 2.45, .02, CLOTH, verts=6)


def coin_pouch_sign_y(x, y, z, s=1.0):
    """Round hanging shop sign facing -y with a gold coin pouch."""
    bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=.75 * s, depth=.1, location=(x, y, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, mat_basic("sign_green", (0.06, 0.18, 0.12), rough=.6))
    bpy.ops.mesh.primitive_torus_add(major_radius=.75 * s, minor_radius=.05 * s, location=(x, y, z), rotation=(math.pi / 2, 0, 0))
    link(bpy.context.object, GOLD)
    sphere(x, y - .1, z - .12 * s, .32 * s, GOLD, sub=3, scale=(1, .45, .9))
    cyl(x, y - .1, z + .12 * s, z + .3 * s, .1 * s, GOLD, verts=12, r2=.18 * s)
    for k in range(3):
        bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=.12 * s, depth=.04, location=(x + (.35 + k * .05) * s, y - .1, z - .45 * s + k * .05 * s), rotation=(math.pi / 2, 0, 0))
        link(bpy.context.object, GOLD)


def handcart(x, y, rot=0.0):
    with rotated((x, y), rot):
        wheel_y(x, y - .75, .5)
        wheel_y(x, y + .75, .5)
        box(x - 1.0, y - .65, .55, x + 1.0, y + .65, .65, WOOD)
        for (yy) in (y - .65, y + .65):
            box(x - 1.0, yy - .04, .65, x + 1.0, yy + .04, 1.0, WOOD)
        beam((x - 1.0, y - .4, .6), (x - 2.3, y - .4, .55), .07, WOOD)
        beam((x - 1.0, y + .4, .6), (x - 2.3, y + .4, .55), .07, WOOD)
        sphere(x - .4, y - .2, .95, .35, mat_basic("sack", (0.5, 0.4, 0.26), rough=.95), sub=2, scale=(1, .9, .8))
        sphere(x + .3, y + .25, .95, .33, mat_basic("sack", (0.5, 0.4, 0.26), rough=.95), sub=2, scale=(1, .9, .8))
        crate(x + .55, y - .25, .45, rot=.2, z=.65)
