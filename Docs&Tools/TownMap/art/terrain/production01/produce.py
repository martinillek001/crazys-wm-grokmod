"""Render approved map01 files with fixed 64-sample Cycles settings."""
import bpy
import hashlib
import json
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
source = here.parent / "map01"
out = here / "parts"
out.mkdir(exist_ok=True)
assert bpy.app.version == (4, 5, 17)
expected = {
    "ground": "13568efd0bc4153d7280d860d9987fb9dbc5a013f4879d6c85e8284dfe04d01b",
    "W1": "ced2685dddd0972920ba8a7caf7a60a94e7cac295267f1a5da4b50d5b11c8018",
}
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def load(name, save=False):
    path = source / (name + ".blend")
    assert sha(path) == expected[name]
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False, use_scripts=False)
    s = bpy.context.scene
    assert s.render.engine == "CYCLES" and s.cycles.use_denoising
    assert not list(bpy.utils.blend_paths(absolute=True, packed=False))
    s.cycles.samples = 64
    s.cycles.use_adaptive_sampling = False
    s.cycles.time_limit = 0
    s.render.use_border = False
    s.render.resolution_percentage = 100
    s.render.filepath = "//" + ("map_bg" if name == "ground" else "W1") + ".png"
    s["purpose"] = "Terrain production 01, 64 samples"
    if save:
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(here / (name + ".blend")), compress=True)
    return s

key = sys.argv[-1]
if key == 'sources':
    load("ground", True)
    load("W1", True)
else:
    name = "W1" if key == "W1" else "ground"
    s = load(name)
    r = s.render
    lo, hi = 0, r.resolution_y
    if name == "ground":
        assert (r.resolution_x,r.resolution_y) == (8000,4240)
        i = int(key)
        assert 0 <= i < 10
        lo, hi = max(0,424*i-64), min(4240,424*(i+1)+64)
        r.use_border = r.use_crop_to_border = True
        r.border_min_y = (4240-hi+.01)/4240
        r.border_max_y = min(1,(4240-lo+.01)/4240)
    target = out / (key+".png")
    r.filepath = str(target)
    bpy.ops.render.render(write_still=True)
    meta = dict(source=expected[name], sha256=sha(target), samples=s.cycles.samples,
                adaptive=s.cycles.use_adaptive_sampling, rows=[lo,hi], engine=r.engine,
                version=bpy.app.version_string, objects=len(s.objects))
    target.with_suffix(".json").write_text(json.dumps(meta,indent=2)+"\n")
