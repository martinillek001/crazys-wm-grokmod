"""Ownership aura overlays for ownable buildings.

    python aura.py <building> <out_dir> <samples> [--sprite]

Renders, with the exact camera of the building sprite, two transparent overlay layers:
  <out_dir>/aura_owned/<building>.png   gold aura  - the player owns the building
  <out_dir>/aura_free/<building>.png    blue aura  - not owned (can be bought)
The building itself is a holdout, so parts of the aura behind it are already cut out.
In the game: draw the building sprite, then the matching aura on top with normal alpha blending.
--sprite also re-renders the building sprite itself into <out_dir>/full/<building>.png (same scene = pixel-exact match).
"""
import sys, os, math, random, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buildings as B
from lib import *  # noqa

STATES = {
    "owned": dict(color=(1.0, 0.58, 0.1), band=1.7, wall_a=.85, wall_h=2.4, rune=2.2, crystal=(1.0, 0.7, 0.25)),
    "free": dict(color=(0.22, 0.48, 1.0), band=1.5, wall_a=.6, wall_h=1.6, rune=2.0, crystal=(0.4, 0.65, 1.0)),
}


def aura_mat(name, color, strength, a_max, kind):
    """Emission mixed with transparency. kind: 'wall' fades up (uv.y), 'band' peaks mid-strip, 'solid' constant."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    N, L = nt.nodes, nt.links
    N.clear()
    out = N.new("ShaderNodeOutputMaterial")
    mix = N.new("ShaderNodeMixShader")
    tr = N.new("ShaderNodeBsdfTransparent")
    em = N.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*color, 1)
    em.inputs["Strength"].default_value = strength
    if kind == "solid":
        mix.inputs[0].default_value = a_max
    else:
        tc = N.new("ShaderNodeTexCoord")
        sep = N.new("ShaderNodeSeparateXYZ")
        L.new(tc.outputs["UV"], sep.inputs[0])
        def op(o, a, b=None):
            n = N.new("ShaderNodeMath")
            n.operation = o
            for i, v in enumerate((a, b)):
                if v is None:
                    continue
                if isinstance(v, (int, float)):
                    n.inputs[i].default_value = v
                else:
                    L.new(v, n.inputs[i])
            return n.outputs[0]
        v = sep.outputs["Y"]
        if kind == "wall":
            f = op("POWER", op("SUBTRACT", 1.0, v), 1.5)
        else:
            f = op("POWER", op("SUBTRACT", 1.0, op("ABSOLUTE", op("SUBTRACT", op("MULTIPLY", v, 2.0), 1.0))), 1.4)
        L.new(op("MULTIPLY", f, a_max), mix.inputs[0])
    L.new(tr.outputs[0], mix.inputs[1])
    L.new(em.outputs[0], mix.inputs[2])
    L.new(mix.outputs[0], out.inputs[0])
    return m


def rrect(x0, y0, x1, y1, r, seg=6):
    pts = []
    for (cx, cy, a0) in ((x1 - r, y0 + r, -math.pi / 2), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, math.pi / 2), (x0 + r, y0 + r, math.pi)):
        for k in range(seg + 1):
            a = a0 + k / seg * math.pi / 2
            pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
    return pts


def strip(ring_a, ring_b, m, name):
    """Closed quad strip between two 3D rings with uv.y 0 on ring_a and 1 on ring_b."""
    n = len(ring_a)
    verts = list(ring_a) + list(ring_b)
    faces = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    uv = me.uv_layers.new(name="UVMap")
    for f in me.polygons:
        for li in f.loop_indices:
            vi = me.loops[li].vertex_index
            uv.data[li].uv = ((vi % n) / n, 0.0 if vi < n else 1.0)
    me.update()
    o = bpy.data.objects.new(name, me)
    COL.objects.link(o)
    o.data.materials.append(m)
    return o


def build_aura(state):
    st = STATES[state]
    x0, y0, x1, y1 = B.PLOT
    c = st["color"]
    made = []
    before = set(o.name for o in bpy.data.objects)
    o_in, o_mid, o_out, R = .2, .45, .9, 1.0
    ring = lambda off, z: [(x, y, z) for (x, y) in rrect(x0 - off, y0 - off, x1 + off, y1 + off, R + off)]
    band = aura_mat(f"band_{state}", c, st["band"], .95, "band")
    halo = aura_mat(f"halo_{state}", c, st["band"] * .8, .7, "band")
    wall = aura_mat(f"wall_{state}", c, st["band"] * .8, st["wall_a"], "wall")
    rune = aura_mat(f"rune_{state}", c, st["rune"], 1.0, "solid")
    strip(ring(o_in, .03), ring(o_out - .25, .03), band, "aura_band")
    strip(ring(-.1, .025), ring(o_out + .5, .025), halo, "aura_halo")
    strip(ring(o_mid, 0.0), ring(o_mid, st["wall_h"]), wall, "aura_wall")
    # runes along the band centre line
    path = rrect(x0 - o_mid + .1, y0 - o_mid + .1, x1 + o_mid - .1, y1 + o_mid - .1, R + o_mid)
    acc, step = 0.0, 1.1
    for (a, b) in zip(path, path[1:] + path[:1]):
        seg = math.hypot(b[0] - a[0], b[1] - a[1])
        t = (step - acc) if acc > 0 else 0.0
        while t <= seg:
            u = t / seg if seg else 0
            px, py = a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u
            s = .13
            poly([(px - s, py, .045), (px, py - s, .045), (px + s, py, .045), (px, py + s, .045)], [(0, 1, 2, 3)], rune, name="aura_rune")
            t += step
        acc = (acc + seg) % step
    # floating crystals on the corners and drifting sparks
    cm = aura_mat(f"crys_{state}", st["crystal"], st["rune"] * .8, 1.0, "solid")
    for (cx, cy) in ((x0 - o_mid, y0 - o_mid), (x1 + o_mid, y0 - o_mid), (x1 + o_mid, y1 + o_mid), (x0 - o_mid, y1 + o_mid)):
        zc = 1.3 if state == "owned" else 1.0
        bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=.28, radius2=0, depth=.7, location=(cx, cy, zc + .35))
        bpy.context.object.data.materials.append(cm)
        bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=.28, radius2=0, depth=.38, location=(cx, cy, zc - .19), rotation=(math.pi, 0, 0))
        bpy.context.object.data.materials.append(cm)
    rnd = random.Random(11)
    spark = aura_mat(f"spark_{state}", c, st["rune"], .9, "solid")
    for k in range(70 if state == "owned" else 40):
        p = path[rnd.randrange(len(path))]
        sphere(p[0] + rnd.uniform(-.25, .25), p[1] + rnd.uniform(-.25, .25), rnd.uniform(.2, st["wall_h"] * 1.1), rnd.uniform(.025, .05), spark, sub=1)
    return [o for o in bpy.data.objects if o.name not in before]


if __name__ == "__main__":
    name, outdir, samples = sys.argv[1], sys.argv[2], int(sys.argv[3])
    with_sprite = "--sprite" in sys.argv
    B.BUILDINGS[name]()
    tmp = os.path.join(outdir, "_tmp", name + ".png")
    os.makedirs(os.path.dirname(tmp), exist_ok=True)
    setup_render(tmp, samples=64, mode="sprite")
    S = bpy.context.scene
    if with_sprite:
        os.makedirs(os.path.join(outdir, "full"), exist_ok=True)
        S.render.filepath = os.path.join(outdir, "full", name + ".png")
        bpy.ops.render.render(write_still=True)
        os.replace(os.path.splitext(tmp)[0] + ".json", os.path.join(outdir, "full", name + ".json"))
    # aura pass: building becomes a holdout, no shadow catcher, emission only
    for o in list(S.objects):
        if o.name.startswith("shadowcatcher"):
            bpy.data.objects.remove(o, do_unlink=True)
        elif o.type == "MESH":
            o.is_holdout = True
    S.cycles.samples = samples
    S.cycles.use_denoising = False
    S.cycles.max_bounces = 1
    S.view_settings.view_transform = "Standard"  # UI overlay: keep the colours saturated
    try:
        S.view_settings.look = "None"
    except Exception:
        pass
    S.view_settings.exposure = 0.0
    for state in ("owned", "free"):
        objs = build_aura(state)
        d = os.path.join(outdir, "aura_" + state)
        os.makedirs(d, exist_ok=True)
        S.render.filepath = os.path.join(d, name + ".png")
        bpy.ops.render.render(write_still=True)
        for o in objs:
            bpy.data.objects.remove(o, do_unlink=True)
    print("AURA DONE", name)
