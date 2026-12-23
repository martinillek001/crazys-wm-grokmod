"""Non-lot test fixture. Run with factory startup in a disposable Blender process."""
import json
import math
from pathlib import Path
import sys

import bpy

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "blender")]
import lib as L
import components as C

args = sys.argv[sys.argv.index("--")+1:]
out = Path(args[0]).resolve()
if out.is_relative_to(HERE.parents[3] / "Resources") or out.is_relative_to(HERE.parents[2]):
    raise SystemExit("Use external staging")
out.mkdir(parents=True, exist_ok=True)
if any(out.iterdir()):
    raise SystemExit("Supply an empty directory for each revision")
rgb = C.srgb
glass = L.mat_basic("honey", rgb("F88813"), emit=rgb("FFAB25"), emit_strength=1.65)
red = L.mat_basic("cranberry", rgb("A12D47"))
rose = L.mat_basic("rose", rgb("ED526C"))
chalk = L.mat_basic("ivory", rgb("FFF1C0"))
stone = [L.STONE_L, L.MARBLE, L.PLASTER]
scene = bpy.context.scene
scene["status"] = "PENDING_OWNER_REVIEW"
scene["purpose"] = "Component tests only"
scene["revision"] = "v0.2"
for index, label in enumerate(["Portal", "Shutters and flowers", "Paired arches"]):
    x = y = (index-1)*3.1
    old = set(scene.objects)
    with L.rotated((x, y), math.radians(24)):
        L.box(x-1.82, y-.99, .01, x+1.82, y+.66, .16, L.DARKSTONE, .045, "base")
        L.box(x-1.68, y, .16, x+1.68, y+.36, 3.92,
              [L.PLASTER, L.PLASTER_ROSE, L.STONE_L][index], .02, "sample")
        L.box(x-1.78, y-.12, 3.92, x+1.78, y+.45, 4.08, L.TIMBER, .025, "cap")
        if index == 0:
            C.portal(x, y, .4, 1.65, 2.98, stone, glass)
            C.scroll_straps(x, y, .4, 1.65, 2.98)
            L.lantern(x+1.32, y-.18, 2.4, light=42)
        elif index == 1:
            C.sash(x, y, 1.3, 1.46, 1.86, glass, red)
            for sign in (-1, 1):
                u = x+sign*1.50
                L.box(u-.065, y-.12, .16, u+.065, y, 3.92, L.TIMBER, .009, "post")
                L.box(x+sign*.365-.023, y-.083, 1.30, x+sign*.365+.023, y-.05, 3.16, L.TIMBER)
            C.hanging_sprays(x, y-.03, .86, 1.64, [chalk, rose])
            C.flower_box(x, y-.03, .86, 1.64, [rose, chalk, red])
        else:
            L.box(x-.088, y-.245, .78, x+.088, y-.16, 2.78, L.MARBLE, .018, "pier")
            for h in (.84, 2.74):
                L.box(x-.17, y-.31, h-.08, x+.17, y, h+.08, L.MARBLE, .012, "pier_cap")
            for u in (x-.69, x+.69):
                spring = C.arch(u, y, .86, .98, 2.47, stone, trim=.18, count=9)
                C.fanlight(u, y-.08, spring, .98, glass, L.TIMBER, 3)
                L.box(u-.49, y-.08, .86, u+.49, y, spring, glass)
                L.box(u-.034, y-.13, .86, u+.034, y-.08, spring, L.TIMBER)
                L.box(u-.49, y-.14, 1.87, u+.49, y-.08, 1.94, L.TIMBER)
                L.box(u-.68, y-.3, .71, u+.68, y, .86, L.MARBLE, .02, "sill")
        bpy.context.view_layer.update()
    group = bpy.data.collections.new(label)
    scene.collection.children.link(group)
    for obj in sorted(set(scene.objects)-old, key=lambda ob: ob.name):
        group.objects.link(obj)
        scene.collection.objects.unlink(obj)

png = out/"bench.png"
L.setup_render(str(png), samples=24, px_per_m=40, margin=1)
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.exposure = .55
scene.cycles.use_denoising = "--no-denoise" not in args
ink = bpy.data.collections.new("Ink")
scene.collection.children.link(ink)
for obj in scene.objects:
    if obj.type == "MESH" and not obj.name.startswith(("shadowcatcher", "pollen", "petal", "foliage")):
        ink.objects.link(obj)
scene.render.use_freestyle = True
fs = bpy.context.view_layer.freestyle_settings
line = fs.linesets[0] if fs.linesets else fs.linesets.new("Architecture")
line.select_by_collection = True
line.collection = ink
line.select_silhouette = line.select_border = line.select_crease = line.select_external_contour = True
line.select_material_boundary = False
if line.linestyle is None:
    line.linestyle = bpy.data.linestyles.new("Workshop ink")
line.linestyle.color = (.10, .038, .025)
line.linestyle.thickness = 1.35
scene.render.filepath = "//bench.png"
bpy.ops.wm.save_as_mainfile(filepath=str(out/"bench.blend"), relative_remap=False)
L.render()
report = dict(status=scene["status"], purpose=scene["purpose"], revision=scene["revision"],
              blender=bpy.app.version_string, objects=len(scene.objects), samples=scene.cycles.samples,
              denoise=scene.cycles.use_denoising, engine=scene.render.engine, device=scene.cycles.device,
              camera=scene.camera.data.type, color=scene.view_settings.view_transform,
              camera_deg=[round(math.degrees(a), 4) for a in scene.camera.rotation_euler],
              sun_deg=[round(math.degrees(a), 4) for a in scene.objects["sun"].rotation_euler])
(out/"report.json").write_text(json.dumps(report, indent=2)+"\n")
print("VC_BENCH", report)
