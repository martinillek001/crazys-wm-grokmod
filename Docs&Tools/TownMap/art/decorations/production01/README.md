# DEC-A1 · Ornament production 01

The five designs in [v01](../v01) were approved at ed928e4. The owner approved all five production renders from 50a1b22 on 2026-12-24. The saved scene status reflects the original export stage. [Run 51660907021](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51660907021) rendered the saved scenes with 64 fixed Cycles samples in Blender 4.5.17 LTS. See run.json for the source revision and archive digests.

| ID | Model |
|---|---|
| A1 | Grand fountain |
| A2 | Garden pavilion |
| A3 | Water bearer fountain |
| A4 | Recumbent lion |
| A5 | Hero with sword |

The full directory contains portable Blender scenes, transparent PNGs with cast shadows at 40 px/m and placement metadata. The lod50 directory contains 20 px/m runtime PNGs and matching JSON. Subtract anchor_px from the projected ground point for the top left of each image. Keep fractional offsets until final placement. The gallery illustrates scale on sample terrain. Fine facial details soften at runtime scale. Live placement and occlusion remain untested.

Verify the delivered files with `sha256sum -c SHA256SUMS.txt`. To inspect one scene, open its blend file and press F12. For a full rebuild work in a disposable copy with v01 alongside production01. Install bpy 4.5.17, Pillow, NumPy and ImageMagick 7. From production01 run

```sh
for id in A1 A2 A3 A4 A5
do
  python -B produce.py "$id" || exit 1
done
python -B audit.py
python -B validate.py
```

The audit checks scene geometry, transforms, material assignments, cameras, lighting and external dependencies. Validation regenerates half-size images using Lanczos and checks dimensions, silhouette overlap and transparency. Encoded file hashes may differ on a rebuild.
