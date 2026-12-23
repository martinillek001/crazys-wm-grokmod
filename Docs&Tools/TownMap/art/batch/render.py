"""One working candidate per process. Never render an approved model."""
import sys, json, math, hashlib, time
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path[:0] = [str(here),str(here.parents[1]/"blender")]
asset, rev, dest = sys.argv[sys.argv.index('--')+1:]
out=Path(dest).resolve()/asset/rev
supported = (rev in ('v01','v02')
             or rev == 'v03' and asset in ('M2','R3','R4','R5','U4','U5','M1','M3','M4','L1','L3','H1','M5','M6','H2','H3','H4','H5','studio','bank','player_house','shop','slave_market','golden_rose_tier_03',
                                          'brothel_2_tier_03','brothel_3_tier_02','brothel_3_tier_03')
             or rev == 'v04' and asset in ('R3','R4','bank','shop','brothel_2_tier_03'))
if out.is_relative_to(here.parents[3]) or not supported:
    raise ValueError("Use external staging and a supported asset revision")
ledger=json.loads((here.parent/'OVERNIGHT_BATCH_STATUS.json').read_text())
row=next(a for a in ledger['assets'] if a['id']==asset)
assert asset in ledger['building_queue']+ledger['prop_pilots']
ref=row['reference']
assert ref['sheet_verified'] and ref['panel_sha256'] and ref['visual_inspection']
if out.exists() and any(out.iterdir()):
    raise ValueError('Refusing to overwrite staged revision')
out.mkdir(parents=True,exist_ok=True)
import bpy
import kit as K
import lib as L
from PIL import Image
new=rev!='v01'
plot=None
kind=row['category']
if kind=='house':
    import houses
    w,d=houses.dims[asset]
    plot=[0,0,d,w]
    K.offset=(d/2,w/2)
    houses.build(asset,new,spaced=rev in ('v03','v04'),center_sides=rev=='v04')
elif kind=='prop':
    import props
    props.build(asset,new)
else:
    import lots
    plot=row['layout']['plot_m']
    a,b,c,d=plot
    K.offset=((a+c)/2,(b+d)/2)
    K.box(0,0,.005,d-b,c-a,.09,L.COBBLE,"Plot")
    lots.build(asset,new,d-b,c-a,revised=rev in ('v03','v04'),signage=rev=='v04' and asset in ('bank','shop'),
               match_awning=rev=='v04' and asset=='brothel_2_tier_03')
ink=K.finish(*K.offset)
png=out/(asset+'.png')
samples=24 if rev in ('v03','v04') else 16 if new else 8
L.setup_render(str(png),samples=samples,px_per_m=40,margin=.72 if kind=='house' else 2.15 if new and row["layout"] and row["layout"]["kind"] in ("ownable","brothel") else 1.15)
s=L.S
s.render.resolution_percentage=100
s.render.image_settings.file_format='PNG'
s.render.image_settings.color_mode='RGBA'
s.view_settings.exposure=.56
s.cycles.max_bounces=4
s.render.threads_mode='FIXED'
s.render.threads=3
s.render.use_freestyle=True
fs=bpy.context.view_layer.freestyle_settings
line=fs.linesets[0] if fs.linesets else fs.linesets.new('Architecture')
line.select_by_collection=True
line.collection=ink
line.select_silhouette=line.select_border=line.select_crease=line.select_external_contour=True
line.select_material_boundary=False
if line.linestyle is None:
    line.linestyle=bpy.data.linestyles.new('Town ink')
line.linestyle.color=(.10,.038,.025)
line.linestyle.thickness=1.28
sprite_objects=len(s.objects)
sprite_color=s.view_settings.view_transform
s['status']='PENDING_OWNER_REVIEW'
s['asset']=asset
s['revision']=rev
s['reference']=ref['sheet']+' '+ref['panel']
s['panel_sha256']=ref['panel_sha256']
s.render.filepath='//'+asset+'.png'
s.render.use_file_extension=True
blend=png.with_suffix('.blend')
bpy.ops.wm.save_as_mainfile(filepath=str(blend),relative_remap=False)
L.render()
meta=json.loads(png.with_suffix('.json').read_text())
W,H=meta['width'],meta['height']
deg=lambda o:[round(math.degrees(v),3) for v in o.rotation_euler]
assert s.camera.data.type=='ORTHO' and deg(s.camera)==[60,0,45]
assert deg(s.objects['sun'])==[40,0,-35] and meta['px_per_m']==40
ax,ay=meta['anchor_px']
cx,cy=meta['center_local']
assert abs(ax-W/2+cx*40)<.051 and abs(ay-H/2-cy*40)<.051
assert W%8==H%8==0 and max(W,H)<=4096 and blend.stat().st_size>10000
with Image.open(png) as im:
    assert im.mode=='RGBA' and im.size==(W,H)
    alpha=im.getchannel('A')
    assert alpha.getextrema()==(0,255)
    bbox=alpha.point(lambda x:255 if x>=250 else 0).getbbox()
    assert bbox and min(bbox[0],bbox[1],W-bbox[2],H-bbox[3])>0
    rt=im.resize((W//2,H//2),Image.Resampling.LANCZOS)
for zoom in (100,50,25):
    rt.resize((W*zoom//200,H*zoom//200),Image.Resampling.LANCZOS).save(out/f'zoom_{zoom}.png')
aura_check={}
if new and row['layout'] and row['layout']['kind'] in ('ownable','brothel'):
    import aura as A
    A.B.PLOT[:]=plot
    s.render.use_freestyle=False
    for ob in list(s.objects):
        if ob.name.startswith("shadowcatcher"):
            bpy.data.objects.remove(ob,do_unlink=True)
        elif ob.type=='MESH':
            ob.is_holdout=True
    s.cycles.samples=24
    s.cycles.use_denoising=False
    s.cycles.max_bounces=1
    s.view_settings.view_transform='Standard'
    s.view_settings.look='None'
    s.view_settings.exposure=0
    for state in ('owned','free'):
        objects=A.build_aura(state)
        file=out/f'aura_{state}.png'
        s.render.filepath=str(file)
        L.render()
        with Image.open(file) as overlay:
            assert overlay.mode=='RGBA' and overlay.size==(W,H)
            bounds=overlay.getchannel('A').point(lambda v:255 if v>4 else 0).getbbox()
            assert bounds and min(bounds[0],bounds[1],W-bounds[2],H-bounds[3])>0
            aura_check[state]=dict(samples=24,bounds=bounds,anchor_px=[ax,ay],size=[W,H])
        for ob in objects:bpy.data.objects.remove(ob,do_unlink=True)

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
result=dict(auras=aura_check,asset=asset,revision=rev,status=s['status'],reference=ref,plot_m=plot,blender=bpy.app.version_string,
            samples=samples,engine=s.render.engine,device=s.cycles.device,color=sprite_color,overlay_color="Standard" if aura_check else None,
            objects=sprite_objects,metadata=meta,solid_bbox=bbox,runtime_size=rt.size,runtime_anchor=[ax/2,ay/2],
            decoded_runtime_bytes=W*H,decor_budget_ok=max(rt.size)<=512 if kind=='house' else None,
            sha256={p.name:digest(p) for p in sorted(out.iterdir()) if p.is_file() and p.suffix in ('.png','.blend','.json')},
            source={p.name:digest(p) for p in (here/'render.py',here/'kit.py',here/('houses.py' if kind=='house' else 'props.py' if kind=='prop' else 'lots.py'),here.parents[1]/'blender/lib.py')})
(out/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('VC_CANDIDATE',asset,rev,rt.size,flush=True)
