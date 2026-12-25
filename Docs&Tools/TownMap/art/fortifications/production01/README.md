# DEC-D · Fortifications production 01

The owner approved D1–D5 and the revised bridge at 2eaa5a3. The owner approved all five production renders and the revised crossing from 6b05dad on 2026-12-25. Saved scene metadata reflects the export stage. [Run 51754586847](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51754586847) rendered the saved designs with Blender 4.5.17 LTS and 64 fixed Cycles samples. See run.json for the source revision and archive digests.

| ID | Scene |
|---|---|
| D1 | 12 m wall module |
| D2 | Decorative closed gate. Keep the approved interactive city_gate unchanged. |
| D3 | Open watchtower |
| D4 | 18 m modular span in full and the complete 54 m crossing in bridge |
| D5 | Stair and landing study without assigned placement |

Open a full/*.blend file and press F12 for a standalone sprite. PNGs include shadows at 40 px/m in full and 20 px/m in lod50. Subtract the matching JSON anchor_px from the projected ground point.

Use bridge/D4.blend for the complete crossing. This file was saved locally with the same crossing.py settings and approved input as the three rendered views. The bridge scene removes the old flat span. Do not layer the modular sprite over the old crossing. Most.png shows the game projection at 20 px/m. Nabrezi.png and Breh.png show inspection angles. Both ramps are 26 m long. No changes were made to live game assets, navigation or collision.

Verify with `sha256sum -c SHA256SUMS.txt`. To regenerate from the repository, run produce.py with a model ID as the last argument or crossing.py with save, Most, Nabrezi or Breh using Blender 4.5.17. Run audit.py and check_bridge.py with matching bpy and validate.py with NumPy, Pillow and ImageMagick 7. The downloadable archive contains the production scenes and previews. Regeneration scripts use sibling v01 and bridge02 from the repository.
