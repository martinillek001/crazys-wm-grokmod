"""Audit actual saved side-window meshes in both versions, using local metre units."""
from pathlib import Path
import bpy, json,sys
stage=Path(sys.argv[-1])
def boxes(o):
    vs=[v.co.copy() for v in o.data.vertices]
    assert len(vs)%8==0
    for i in range(0,len(vs),8):
        pts=vs[i:i+8]
        yield tuple(round(f(v[k] for v in pts),6) for k in range(3) for f in (min,max))
def inspect(id,rev):
    bpy.ops.wm.open_mainfile(filepath=str(stage/id/rev/(id+'.blend')),load_ui=False,use_scripts=False)
    obs=bpy.context.scene.objects
    wall=-2.59 if id=='R3' else -1.50
    centers={}
    for x1,x2,y1,y2,z1,z2 in boxes(obs['Sash']):
        if abs(x1-wall+.191)<.001 and z2-z1>.9:
            centers.setdefault('lower' if z1<3 else 'upper',[]).append(round((y1+y2)/2,6))
    for v in centers.values():v.sort()
    if id=='R4':
        frames=[(a,b) for x1,x2,a,b,z1,z2 in boxes(obs['Frames']) if abs(x1-wall+.1075)<.001 and abs(z1-3.98)<.001]
        if rev=='v04':
            (a,b),(c,d)=sorted(frames)
            centers['clear_spans']=[round(a+1.48,6),round(c-b,6),round(3.68-d,6)]
    return centers
for id in ['R3','R4']:
    old=inspect(id,'v03')
    now=inspect(id,'v04')
    print(id,old,now,flush=True)
    if id=='R3':
        for level in ['lower','upper']:
            assert all(abs(n-ref)<.00001 for n,ref in zip(now[level],[-1.09,1.09])) and len(now[level])==2
            assert all(abs(abs(n-o)-.45)<.00001 for n,o in zip(now[level],old[level]))
    else:
        assert now['lower']==old['lower'] and len(now['lower'])==1 and len(now['upper'])==2
        assert max(now['clear_spans'])-min(now['clear_spans'])<.00001
    (stage/id/'v04'/'window_audit.json').write_text(json.dumps(dict(asset=id,units='m',coordinates='Local Y of the vertical sash centre, before plot transform',v03=old,v04=now),indent=2)+'\n')
