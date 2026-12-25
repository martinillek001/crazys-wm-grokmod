"""Render one approved view or save the self-contained production scene."""

from pathlib import Path
import bpy, hashlib, json, math, sys
from mathutils import Vector

root = Path(__file__).resolve().parent
src = root.parent / "bridge02"
here = root / "bridge"
here.mkdir(exist_ok=True)
key = sys.argv[-1]
assert bpy.app.version == (4, 5, 17)
digest = hashlib.sha256((src / "D4.blend").read_bytes()).hexdigest()
assert digest == json.loads((src / "validation.json").read_text())["scene_sha256"]
assert "approved" in (src / "README.md").read_text()
bpy.ops.wm.open_mainfile(
    filepath=str(src / "D4.blend"), load_ui=False, use_scripts=False
)
s = bpy.context.scene
s.cycles.samples = 64
s.cycles.use_adaptive_sampling = False
s.cycles.time_limit = 0
s["purpose"] = "DEC-D | East crossing | Production review"
s["approved_sha256"] = digest
s.render.filepath = "//Most.png"


def view(name, target, scale, w, h, ang):
    cam = s.camera
    cam.rotation_euler = (math.radians(ang[0]), 0, math.radians(ang[1]))
    cam.location = Vector(target) + cam.rotation_euler.to_matrix() @ Vector((0, 0, 220))
    cam.data.ortho_scale = scale
    s.render.resolution_x = w
    s.render.resolution_y = h
    s.render.filepath = "//" + name + ".png"
    bpy.context.view_layer.update()


def render(name):
    s.render.filepath = str(here / (name + ".png"))
    bpy.ops.render.render(write_still=True)


if key == "save":
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(here / "D4.blend"), compress=True)
else:
    assert key in ["Most", "Nabrezi", "Breh"]
    if key == "Nabrezi":
        view("Nabrezi", (103, 27, 1.7), 36, 1080, 516, (73, 23))
    if key == "Breh":
        view("Breh", (164, 27, 1.7), 46, 1150, 480, (70, 23))
    render(key)
