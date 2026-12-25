# DEC-D · Fortifications 01

All five designs were approved on 2026-12-25, including the [revised D4 crossing](../bridge02). [Run 51682457929](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51682457929) uses Blender 4.5.17 LTS and 16 Cycles samples. See panels.json for reference rectangles and hashes. The LOT-B interactive city gate and the live map remain unchanged.

| ID | Use and constraints |
|---|---|
| D1 | 12 m wall module along X. Core 2.2 m deep, 7 m to the walk. End piers, battlements and plants extend outside the core. |
| D2 | Closed ornamental gate with twin turrets. Separate concept only. Never substitute for city_gate or place across the main road. |
| D3 | Open watchtower with a 2.35 m shaft radius. Gallery uses the southern tower position at (30, -100). |
| D4 | Three arches per 18 m module. Repeat at X 113, 131 and 149 along Y 27 to span the 54 m river. The deck is 5.6 m wide. Its top is 4.392 m above the module origin. The existing map deck is at 0.9 m. Use the approved bridge02 approaches and river elevation for integration. |
| D5 | Standalone 14-step stair and landing. No new terrace in the layout. |

Gallery composites are for scale. They do not test live occlusion, shadow overlaps or collisions. For continuous walls and bridges, assemble the geometry before rendering terrain to avoid sprite seams.

Open full/*.blend in Blender 4.5.17 and press F12. Each scene is self-contained. Transparent PNGs with shadows use 40 px/m in full and 20 px/m in lod50. Subtract the matching JSON anchor_px from the projected ground point for the top left. Verify with `sha256sum -c SHA256SUMS.txt`.

In a disposable copy run `blender -b --factory-startup --threads 4 --python-exit-code 1 -P fort.py -- D1` with the desired ID. The generator uses the shared TownMap blender/lib.py or adjacent lib.py in the ZIP. Move the three generated files into full/ before running audit.py with bpy 4.5.17 and validate.py with Pillow and ImageMagick 7. Validation regenerates lod50.
