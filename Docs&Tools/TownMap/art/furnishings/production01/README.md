# DEC-A2 · Street furniture production 01

All eleven [designs](../v01) were approved at e48bced. The owner approved all eleven production renders from 17c24c8 on 2026-12-24. Saved scene metadata reflects the original export stage. [Run 51673047416](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51673047416) rendered the saved scenes with 64 fixed Cycles samples in Blender 4.5.17 LTS. See run.json for the source revision and archive digests.

| IDs | Independent models in order |
|---|---|
| A2-1a, b, c | Triple lamp, upright lantern, hanging lantern with masonry pier |
| A2-2a, b | Ornamental bench, plain bench |
| A2-3a, b, c | Rose urn, wisteria trough, terracotta rose pot |
| A2-4 | Wisteria pergola |
| A2-5a, b | Stone balustrade, bronze fence with roses |

The full directory contains portable Blender scenes, transparent PNGs with shadows at 40 px/m and placement metadata. The lod50 directory contains 20 px/m runtime PNGs and matching JSON. Subtract anchor_px from the projected ground point for the top left of each sprite. Keep fractional offsets until final placement. Gallery positions illustrate scale. Fine metalwork softens at small sizes. Live placement and occlusion remain untested.

Check the delivered files with `sha256sum -c SHA256SUMS.txt`. Open a scene and press F12 to preview. To rebuild use a disposable copy with v01 alongside production01. Install bpy 4.5.17, Pillow, NumPy and ImageMagick 7. Run from production01.

```sh
for id in A2-1a A2-1b A2-1c A2-2a A2-2b A2-3a A2-3b A2-3c A2-4 A2-5a A2-5b
do
  python -B produce.py "$id" || exit 1
done
python -B audit.py
python -B validate.py
```

The audit compares geometry, transforms, material assignments, cameras and lighting against the approved designs and checks for external files. Validation regenerates half-size images with Lanczos and checks dimensions, silhouette overlap and transparency. Encoded file hashes may differ on a rebuild.
