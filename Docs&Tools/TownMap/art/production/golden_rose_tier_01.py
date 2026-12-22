"""Production candidate of the accepted v0.2 Golden Rose pilot. No live assets touched."""
import bpy, sys, runpy, json, os, time
from pathlib import Path
out=Path(sys.argv[sys.argv.index("--")+1]).resolve()
full=out/"full"
full.mkdir(parents=True,exist_ok=True)
sys.argv=["blender","--",str(full),"64"]
pilot=runpy.run_path(str(Path(__file__).resolve().parents[1]/"pilots/golden_rose_tier_01.py"))
import aura as A
name="golden_rose_tier_01"
scene=bpy.context.scene
meta=json.loads((full/(name+".json")).read_text())
assert meta["camera"]["rot_deg"]==[60,0,45]
assert meta["px_per_m"]==40
A.B.PLOT[:]=pilot["plot"]
# Same geometry, camera and canvas for both ownership overlays.
scene.render.use_freestyle=False
for o in list(scene.objects):
    if o.name.startswith("shadowcatcher"):
        bpy.data.objects.remove(o,do_unlink=True)
    elif o.type=="MESH":
        o.is_holdout=True
scene.cycles.samples=24
scene.cycles.use_denoising=False
scene.cycles.max_bounces=1
scene.view_settings.view_transform="Standard"
try: scene.view_settings.look="None"
except Exception: pass
scene.view_settings.exposure=0.0
for state in ("owned","free"):
    objs=A.build_aura(state)
    folder=out/("aura_"+state)/"full"
    folder.mkdir(parents=True,exist_ok=True)
    scene.render.filepath=str(folder/(name+".png"))
    bpy.ops.render.render(write_still=True)
    for o in objs: bpy.data.objects.remove(o,do_unlink=True)
print("VC_PRODUCTION_AURAS_DONE",flush=True)
