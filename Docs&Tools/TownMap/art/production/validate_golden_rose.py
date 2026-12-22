"""Validate staging exports and generate exact game-scale previews."""
import sys,json,hashlib
from pathlib import Path
from PIL import Image,ImageDraw
root=Path(sys.argv[1])
name="golden_rose_tier_01"
src=root/"full"/(name+".png")
meta=json.loads(src.with_suffix(".json").read_text())
w,h=meta["width"],meta["height"]
assert w%2==h%2==0
assert max(w//2,h//2)<=2048
layers={}
for kind,folder in [("sprite",root/"full"),("owned",root/"aura_owned"/"full"),("free",root/"aura_free"/"full")]:
    p=folder/(name+".png")
    with Image.open(p) as raw:
        assert raw.mode=="RGBA" and raw.size==(w,h), (kind,raw.mode,raw.size)
        alpha=raw.getchannel("A")
        assert alpha.getextrema()[0]==0 and alpha.getextrema()[1]>0
        # The aura must not run into the canvas boundary.
        if kind!="sprite":
            bbox=alpha.getbbox()
            assert bbox[0]>0 and bbox[1]>0 and bbox[2]<w and bbox[3]<h,(kind,bbox)
        dest=(root if kind=="sprite" else folder.parent)/"lod50"
        dest.mkdir(exist_ok=True)
        im=raw.resize((w//2,h//2),Image.Resampling.LANCZOS)
        im.save(dest/(name+".png"))
        layers[kind]=im
# Game draws half-sized sprite at zoom 1, then scales that at lower zooms.
for zoom in (1,.5,.25):
    size=tuple(max(1,round(v*zoom)) for v in layers["sprite"].size)
    panel=Image.new("RGBA",(size[0]*3+32,size[1]+36),(99,89,77,255))
    draw=ImageDraw.Draw(panel)
    for i,kind in enumerate(("sprite","owned","free")):
        img=layers["sprite"].copy()
        if kind!="sprite": img=Image.alpha_composite(img,layers[kind])
        img=img.resize(size,Image.Resampling.LANCZOS)
        x=8+i*(size[0]+8)
        panel.alpha_composite(img,(x,24))
        draw.text((x+3,6),kind,fill="white")
    panel.convert("RGB").save(root/("preview_zoom_"+str(zoom)+".png"))
files={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in root.rglob("*") if p.is_file() and p.suffix in (".png",".json",".blend")}
report={"status":"PRODUCTION_CANDIDATE_REVIEW_REQUIRED","reference":"EST-GR left panel","source_pilot":"6ffe0c9","full_size":[w,h],"runtime_size":[w//2,h//2],"runtime_anchor":[v/2 for v in meta["anchor_px"]],"decoded_runtime_bytes":3*(w//2)*(h//2)*4,"sha256":files}
(root/"production_report.json").write_text(json.dumps(report,indent=2))
print("VC_PRODUCTION_VALIDATED",json.dumps({k:v for k,v in report.items() if k!="sha256"}),flush=True)
