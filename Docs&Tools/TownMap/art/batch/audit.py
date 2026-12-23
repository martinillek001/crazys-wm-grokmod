"""Audit staging and revision source against the local art branch. Never render."""
import json
import hashlib
from functools import lru_cache
from pathlib import Path
import subprocess
import sys
from PIL import Image

root=Path(__file__).resolve().parents[1]
data=json.loads((root/'OVERNIGHT_BATCH_STATUS.json').read_text())
stage=Path(sys.argv[1])
digest=lambda x: hashlib.sha256(x).hexdigest()


@lru_cache(None)
def version(commit,file):
    base='Docs&Tools/TownMap/'
    folder='blender/' if file=='lib.py' else 'art/batch/'
    return digest(subprocess.check_output(['git','show',commit+':'+base+folder+file],cwd=root))


for a in data['assets']:
    if a['id'] not in data['building_queue']+data['prop_pilots']:continue
    revisions=('v01','v02')+tuple(r for r in ('v03','v04') if a.get(r))
    for rev in revisions:
        directory=stage/a['id']/rev
        if not (directory/'validation.json').is_file():
            print('Missing',a['id'],rev)
            continue
        v=json.loads((directory/'validation.json').read_text())
        for file,h in v['sha256'].items():assert digest((directory/file).read_bytes())==h
        for file,h in v['source'].items():
            commit=a[rev].get('source_overrides',{}).get(file,a[rev].get('source_commit'))
            if not commit or version(commit,file)!=h: print('Check source',a['id'],rev,file,commit,h)
        assert v['reference']['panel_sha256']==a['reference']['panel_sha256']
        assert v['engine']=='CYCLES' and v['device']=='CPU' and v['color']=='AgX'
        assert v['status']=='PENDING_OWNER_REVIEW' and v['blender'].startswith('4.5.17')
        assert v['samples']=={'v01':8,'v02':16,'v03':24,'v04':24}[rev]
        if rev in ('v03','v04'):
            report=json.loads((directory/'scene_audit.json').read_text())
            assert report['reopened'] and report['revision']==rev and report['asset']==a['id']
            assert a[rev]['sha256']==v['sha256']
            assert report['blend_sha256']==v['sha256'][a['id']+'.blend']
            assert report['samples']==24 and report['sprite_color']=='AgX'
        assert v['decor_budget_ok']!=False
        if a['layout']:assert v['plot_m']==a['layout']['plot_m']
        expected=rev!='v01' and a['layout'] and a['layout']['kind'] in ('ownable','brothel')
        assert set(v.get('auras',{}))==({'free','owned'} if expected else set())
        assert (directory/(a['id']+'.blend')).read_bytes()[:7]==b'BLENDER'
        for pct in (25,50,100):
            with Image.open(directory/f'zoom_{pct}.png') as im:
                assert im.mode=='RGBA' and im.size==tuple(i*pct//100 for i in v['runtime_size'])
                im.verify()
    if (stage/a['id']/'v02/validation.json').exists():
        for suffix in ['png','blend']:
            assert len({digest((stage/a['id']/rev/(a['id']+'.'+suffix)).read_bytes()) for rev in revisions})==len(revisions)
