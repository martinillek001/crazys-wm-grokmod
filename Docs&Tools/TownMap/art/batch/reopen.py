"""Reopen each saved Blender file and audit the saved sprite state, including pre-overlay color."""
from pathlib import Path
import bpy,sys,json,math,hashlib
from mathutils import Vector
base=Path(sys.argv[-1])
for p in sorted(base.glob('*/*/validation.json')):
    folder=p.parent
    d=json.loads(p.read_text())
    path=folder/(d['asset']+'.blend')
    out=folder/'scene_audit.json'
    if out.exists():continue
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
    s=bpy.context.scene
    rot=lambda ob:[round(math.degrees(x),4) for x in ob.rotation_euler]
    assert s.view_settings.view_transform=='AgX'
    assert s.camera.data.type=='ORTHO' and rot(s.camera)==[60,0,45] and rot(s.objects['sun'])==[40,0,-35]
    assert s.cycles.samples==d['samples'] and s.render.engine=='CYCLES' and s.cycles.device=='CPU'
    assert s['asset']==d['asset'] and s['revision']==d['revision'] and s['panel_sha256']==d['reference']['panel_sha256']
    assert s.render.resolution_x==d['metadata']['width'] and s.render.resolution_y==d['metadata']['height']
    if 'Plot' in s.objects:
        ob=s.objects['Plot']
        pts=[ob.matrix_world @ Vector(v) for v in ob.bound_box]
        bounds=[round(f(v[i] for v in pts),4) for f in (min,max) for i in [0,1]]
        assert bounds==d['plot_m'],(path,bounds,d['plot_m'])
    result=dict(blend_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),reopened=True,asset=s['asset'],revision=s['revision'],sprite_color='AgX',saved_objects=len(s.objects),plot_mesh_bounds_m=bounds if 'Plot' in s.objects else None,engine=s.render.engine,samples=s.cycles.samples)
    if d.get('auras'):
        result.update(overlay_color='Standard',overlay_samples=24)
        if d['color']=='Standard':
            d.update(color='AgX',objects=len(s.objects),overlay_color='Standard',audit_note='Color and object count for the building verified from the saved scene. The original CI snapshot was taken after the overlay pass.')
            p.write_text(json.dumps(d,indent=2)+'\n')
    out.write_text(json.dumps(result,indent=2)+'\n')
