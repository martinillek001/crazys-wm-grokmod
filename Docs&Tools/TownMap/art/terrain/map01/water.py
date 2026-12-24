"""Extract the W1 water-only meshes and render a study of the current at 20 px/m."""

from pathlib import Path
import bpy
from mathutils import Vector

root = Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(
    filepath=str(root / "ground.blend"), load_ui=False, use_scripts=False
)
s = bpy.context.scene
names = {"River", "Shallows", "Wavelets", "Foam"}
assert names.issubset({o.name.split(".")[0] for o in s.objects})
bpy.data.batch_remove(
    ids=[o for o in s.objects if o.type == "MESH" and o.name.split(".")[0] not in names]
)
bpy.ops.outliner.orphans_purge(do_recursive=True)
s["purpose"] = "W1 standalone water surface · pending owner review"
s.render.film_transparent = True
s.render.image_settings.color_mode = "RGBA"
s.render.resolution_x = 1024
s.render.resolution_y = 480
s.camera.data.ortho_scale = 51.2
s.camera.location = Vector(
    (131, 0, -0.35)
) + s.camera.rotation_euler.to_matrix() @ Vector((0, 0, 600))
s.render.filepath = "//W1.png"
s.render.use_border = False
s.cycles.samples = 12
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(root / "W1.blend"), compress=True)
s.render.filepath = str(root / "W1.png")
bpy.ops.render.render(write_still=True)
print([o.name for o in s.objects])
