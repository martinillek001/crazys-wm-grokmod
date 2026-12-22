"""Validate Temple staging sprite and generate runtime previews."""
import sys,json,hashlib
from pathlib import Path
from PIL import Image
root=Path(sys.argv[1])
src=root/"full"/"temple_v02.png"
meta=json.loads(src.with_suffix(".json").read_text())
w,h=meta["width"],meta["height"]
assert meta["camera"]["rot_deg"]==[60,0,45]
assert meta["sun_rot_deg"]==[40,0,-35]
assert meta["px_per_m"]==40
assert w%2==h%2==0 and max(w//2,h//2)<=2048
assert 0<meta["anchor_px"][0]<w and 0<meta["anchor_px"][1]<h
with Image.open(src) as raw:
    assert raw.mode=="RGBA" and raw.size==(w,h)
    assert raw.getchannel("A").getextrema()==(0,255)
    # Ignore tiny shadow noise; solid architecture must not touch the frame.
    bbox=raw.getchannel("A").point(lambda a:255 if a>=250 else 0).getbbox()
    assert bbox and bbox[0]>0 and bbox[1]>0 and bbox[2]<w and bbox[3]<h,bbox
    runtime=raw.resize((w//2,h//2),Image.Resampling.LANCZOS)
dest=root/"lod50"
dest.mkdir(exist_ok=True)
runtime.save(dest/"temple.png")
for zoom in (1,.5,.25):
    im=runtime.resize(tuple(max(1,round(v*zoom)) for v in runtime.size),Image.Resampling.LANCZOS)
    bg=Image.new("RGBA",im.size,(99,89,77,255))
    bg.alpha_composite(im)
    bg.convert("RGB").save(root/("preview_zoom_"+str(zoom)+".png"))
assert (root/"full"/"temple_v02.blend").stat().st_size>0
assert json.loads((root/"full"/"report.json").read_text())["samples"]==64
files={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in root.rglob("*") if p.is_file() and p.suffix in (".png",".json",".blend")}
report={"status":"PRODUCTION_CANDIDATE_REVIEW_REQUIRED","asset":"temple","reference":"LOT-A r1c2","source_pilot":"291d8cc","samples":64,"full_size":[w,h],"runtime_size":[w//2,h//2],"runtime_anchor":[v/2 for v in meta["anchor_px"]],"decoded_runtime_bytes":w//2*(h//2)*4,"ownership_auras":False,"solid_bbox":bbox,"sha256":files}
(root/"production_report.json").write_text(json.dumps(report,indent=2))
print("VC_TEMPLE_PRODUCTION_VALIDATED",json.dumps(report),flush=True)
