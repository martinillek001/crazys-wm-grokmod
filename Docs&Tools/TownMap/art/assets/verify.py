"""Check the Velvet Crown assets with Python 3 or Blender in background mode."""
import hashlib
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parent


def require(condition, description):
    if not condition:
        raise ValueError(description)


def check_files():
    sums = {}
    for line in (ROOT / 'SHA256SUMS.txt').read_text(encoding='utf-8').splitlines():
        digest, name = line.split('  ', 1)
        require(name not in sums, f'Duplicate checksum for {name}')
        sums[name] = digest
        actual = hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
        require(actual == digest, f'Checksum mismatch for {name}')
    catalog = json.loads((ROOT / 'catalog.json').read_text(encoding='utf-8'))
    referenced = {'catalog.json'}
    keys = set()
    for entry in catalog['assets']:
        key = entry['stage'], entry['id']
        require(key not in keys, f'Duplicate entry {key}')
        keys.add(key)
        referenced.add(entry['scene'])
        require((ROOT / entry['scene']).read_bytes()[:7] == b'BLENDER', key)
        anchors = []
        for prefix, scale in (('', 40), ('half_', 20)):
            name = entry[prefix + 'metadata']
            referenced.add(name)
            meta = json.loads((ROOT / name).read_text(encoding='utf-8'))
            require(meta['px_per_m'] == scale, name)
            anchors.append([v / scale for v in meta['anchor_px']])
            size = 'full' if scale == 40 else 'lod50'
            images = [entry[prefix + 'sprite']]
            images.extend(p for k, p in entry['overlays'].items() if k.endswith('/' + size))
            for path in images:
                referenced.add(path)
                with (ROOT / path).open('rb') as f:
                    header = f.read(26)
                require(header[:8] == b'\x89PNG\r\n\x1a\n' and header[25] == 6, path)
                require(struct.unpack('>II', header[16:24]) == (meta['width'], meta['height']), path)
        require(anchors[0] == anchors[1], f'Anchor mismatch for {key}')
    require(set(sums) == referenced, f'Inventory differs: {set(sums) ^ referenced}')
    print(f'Verified {len(sums)} files for {len(keys)} scenes.')
    return catalog['assets']


def check_blender(entries):
    import bpy
    require(bpy.app.background, 'Use a fresh Blender background process.')
    for entry in entries:
        name = entry['scene']
        bpy.ops.wm.open_mainfile(filepath=str(ROOT / name), load_ui=False, use_scripts=False)
        s = bpy.context.scene
        external = list(bpy.utils.blend_paths(absolute=True, packed=False))
        require(not external, f'External dependencies for {name}: {external}')
        require(s.camera and s.camera.data.type == 'ORTHO', name)
        require(s.render.engine == 'CYCLES' and s.cycles.samples == entry['samples'], name)
        require(s.render.film_transparent and s.view_settings.view_transform == 'AgX', name)
        require(any(obj.type == 'MESH' for obj in s.objects), name)
        meta = json.loads((ROOT / entry['metadata']).read_text())
        require((s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage)
                == (meta['width'], meta['height'], 100), name)
        if 'asset' in s:
            require(s['asset'] == entry['id'] and s['revision'] == entry['revision'], name)
    print(f'Blender {bpy.app.version_string} opened {len(entries)} self-contained scenes.')


if __name__ == '__main__':
    entries = check_files()
    if '--scenes' in sys.argv:
        check_blender(entries)
