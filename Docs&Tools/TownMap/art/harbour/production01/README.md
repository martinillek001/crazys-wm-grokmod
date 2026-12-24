# DEC-C · Harbour production 01

All five [designs](../v01) were approved at 84065ba. [Run 51681256244](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51681256244) renders the original scenes with 64 fixed Cycles samples. The owner approved all five production renders from a6947ab on 2026-12-24. Saved scenes retain their export-time status.

| ID | Model |
|---|---|
| C1 | Timber pier, deck 19 × 3.4 m |
| C2 | Hand-powered crane |
| C3 | Trading ship oriented for a berth |
| C4 | Fishing boat |
| C5 | Grouped cargo with anchor |

Open full/*.blend in Blender 4.5.17 LTS and press F12. Each scene is self-contained. Transparent PNGs include shadows. Use full at 40 px/m or lod50 at 20 px/m. Subtract the matching JSON anchor_px from the projected ground point for the image origin. Place C1 along X. The gallery shows illustrative crane and cargo positions. Live placement, depth sorting and water effects remain untested.

Run `sha256sum -c SHA256SUMS.txt` in this directory to verify the archive. For a fresh render in a disposable copy with sibling v01, run `blender -b --factory-startup --threads 4 --python-exit-code 1 -P produce.py -- C3` with the desired model ID. Run audit.py with bpy 4.5.17 for scene checks and validate.py with NumPy, Pillow and ImageMagick 7 to regenerate lod50 and compare silhouettes.
