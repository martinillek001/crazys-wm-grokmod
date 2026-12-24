"""Validate provenance and seam continuity before assembling the lossless master."""
from pathlib import Path
import hashlib
import json
import subprocess
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parent
parts = root / 'parts'
sources = {name: hashlib.sha256((root.parent/'map01'/name).read_bytes()).hexdigest()
           for name in ('W1.blend','ground.blend')}
measurements = {}
bands = []
for i in range(-1,10):
    key = 'W1' if i < 0 else str(i)
    meta = json.loads((parts/(key+'.json')).read_text())
    source = sources['W1.blend' if i<0 else 'ground.blend']
    assert meta['source']==source and meta['samples']==64 and not meta['adaptive']
    assert meta['engine']=='CYCLES' and meta['version'].startswith('4.5.17')
    png = parts/(key+'.png')
    assert hashlib.sha256(png.read_bytes()).hexdigest()==meta['sha256']
    measurements[key] = meta
    with Image.open(png) as im:
        if i<0:
            assert im.size==(1024,480) and im.mode=='RGBA'
            (root/'W1.png').write_bytes(png.read_bytes())
            continue
        lo,hi=max(0,i*424-64),min(4240,(i+1)*424+64)
        assert meta['rows']==[lo,hi] and im.size==(8000,hi-lo) and im.mode=='RGB'
        pixels=np.asarray(im)
        if i:
            error=float(np.abs(pixels[58:71]-last).mean())
            assert error < 3, (key,error)
            meta['overlap_mae']=round(error,4)
        last=pixels[-70:-57].astype(np.int16)
    band=parts/('core'+key+'.png')
    subprocess.run(['magick',str(png),'-crop',f'8000x424+0+{424*i-lo}','+repage',str(band)],check=True)
    bands.append(str(band))
subprocess.run(['magick',*bands,'-append','+repage',str(root/'map_bg.png')],check=True)
(root/'render_checks.json').write_text(json.dumps(measurements,indent=2)+'\n')
