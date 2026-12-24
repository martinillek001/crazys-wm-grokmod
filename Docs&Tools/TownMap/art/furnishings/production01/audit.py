"""Reopen all production scenes and verify the scene contents against v01."""

import bpy, hashlib, json
from pathlib import Path
from array import array

root = Path(__file__).resolve().parent


def check(path, prod):
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False, use_scripts=False)
    s = bpy.context.scene
    assert not list(bpy.utils.blend_paths(absolute=True, packed=False))
    assert s.render.film_transparent and s.render.engine == "CYCLES"
    assert s.cycles.samples == (64 if prod else 16)
    if prod:
        assert not s.cycles.use_adaptive_sampling
        assert (
            s["approved_sha256"]
            == hashlib.sha256(
                (root.parent / "v01" / "full" / path.name).read_bytes()
            ).hexdigest()
        )
    h = hashlib.sha256()

    def feed(x):
        h.update(repr(x).encode())

    feed(
        (
            s.camera.data.ortho_scale,
            s.view_settings.exposure,
            s.view_settings.view_transform,
            s.render.resolution_x,
            s.render.resolution_y,
        )
    )
    for ob in sorted(s.objects, key=lambda o: o.name):
        feed((ob.name, list(map(tuple, ob.matrix_world))))
        if ob.type == "LIGHT":
            feed((ob.data.energy, tuple(ob.data.color)))
        if ob.type == "MESH":
            mesh = ob.data
            for seq, prop, count, kind in [
                (mesh.vertices, "co", 3, "f"),
                (mesh.loops, "vertex_index", 1, "i"),
                (mesh.polygons, "material_index", 1, "i"),
            ]:
                buf = array(kind, [0]) * (count * len(seq))
                seq.foreach_get(prop, buf)
                h.update(buf.tobytes())
            feed([m.name for m in mesh.materials])
    return h.hexdigest()


records = {}
for key in "A2-1a A2-1b A2-1c A2-2a A2-2b A2-3a A2-3b A2-3c A2-4 A2-5a A2-5b".split():
    name = key + ".blend"
    a = check(root.parent / "v01" / "full" / name, False)
    assert a == check(root / "full" / name, True)
    records[name] = a
(root / "scene_checks.json").write_text(json.dumps(records, indent=2) + "\n")
