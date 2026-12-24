from pathlib import Path
import bpy, json

d = {}
for p in sorted(Path("full").resolve().glob("*.blend")):
    bpy.ops.wm.open_mainfile(filepath=str(p), load_ui=False, use_scripts=False)
    s = bpy.context.scene
    paths = list(bpy.utils.blend_paths(absolute=True, packed=False))
    print(p.stem, paths, s.cycles.samples, s.render.filepath)
    assert not paths and s.camera.data.type == "ORTHO"
    m = json.loads(p.with_suffix(".json").read_text())
    assert (s.render.resolution_x, s.render.resolution_y) == (m["width"], m["height"])
    d[p.stem] = dict(
        samples=s.cycles.samples, external_paths=paths, objects=len(s.objects)
    )
Path("scenes.json").write_text(json.dumps(d, indent=2) + "\n")
assert len(d) == 11 and all(v["samples"] == 16 for v in d.values())
