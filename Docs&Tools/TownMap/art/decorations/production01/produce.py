"""Render one approved DEC-A1 design from its saved scene, without remodelling."""

import bpy
import hashlib
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parent
src = root.parent / "v01" / "full"
key = sys.argv[-1]
assert key in ("A1", "A2", "A3", "A4", "A5")
assert bpy.app.version == (4, 5, 17)
out = root / "full"
out.mkdir(exist_ok=True)
hashes = {
    Path(n).name: h
    for h, n in (
        s.split() for s in (src.parent / "SHA256SUMS.txt").read_text().splitlines()
    )
    if n.startswith("full/")
}
for ext in (".blend", ".json"):
    name = key + ext
    assert hashlib.sha256((src / name).read_bytes()).hexdigest() == hashes[name]
meta = json.loads((src / name).read_text())
bpy.ops.wm.open_mainfile(
    filepath=str(src / (key + ".blend")), load_ui=False, use_scripts=False
)
s = bpy.context.scene
assert (
    json.loads((src.parent / "panels.json").read_text())["panels"][key]["status"]
    == "APPROVED_WORKING_DESIGN"
)
s["reference"] = "DEC-A1 / " + key
assert not list(bpy.utils.blend_paths(absolute=True, packed=False))
assert (s.render.resolution_x, s.render.resolution_y) == (meta["width"], meta["height"])
assert s.render.engine == "CYCLES" and s.render.film_transparent
s.cycles.samples = 64
s.cycles.use_adaptive_sampling = False
s.cycles.time_limit = 0
s.render.filepath = "//" + key + ".png"
s["status"] = "PRODUCTION_PENDING_OWNER_REVIEW"
s["approved_sha256"] = hashes[key + ".blend"]
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(out / (key + ".blend")), compress=True)
s.render.filepath = str(out / (key + ".png"))
bpy.ops.render.render(write_still=True)
(out / name).write_bytes((src / name).read_bytes())
