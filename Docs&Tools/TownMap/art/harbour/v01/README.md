# DEC-C · Harbour studies

The owner approved all five 16-sample designs on 2026-12-24. Production renders await separate review. [Run 51678493620](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51678493620) uses Blender 4.5.17 LTS and the shared town library. See panels.json for reference rectangles and checksums and run.json for source revision and archive verification.

| ID | Model | Preview placement |
|---|---|---|
| C1 | Timber pier with piles, ropes and hanging lantern | Deck runs 19 m along X and spans 3.4 m. Centre at X 112.5. |
| C2 | Hand-powered crane with windlass, sling and stone base | Illustrative quay position |
| C3 | Three-masted trading ship | Along the pier at X 115 and Y 4.3 m north of its centre |
| C4 | Open fishing boat with net and oars | Two instances at X 109 and 115 on opposite sides of the northern pier |
| C5 | Harbour cargo with anchor, net, barrels, crates and sacks | One grouped prop at an illustrative quay position |

The offline gallery composites sprites at 20 px/m over approved terrain. It shows the middle and northern piers from the three town_map.py positions at Y -78, -45 and -12. These examples do not test live depth sorting, water animation or game integration. The current ship angle is for the berths. An upriver view would need a separate rotation at map assembly.

Open full/*.blend with Blender 4.5.17 LTS and press F12. Each full PNG is transparent at 40 px/m with a cast shadow. Use lod50 at 20 px/m. Subtract the matching JSON anchor_px from the projected ground point for the top left of each sprite.

Verify the delivered files with `sha256sum -c SHA256SUMS.txt`. To regenerate a study in a disposable copy run `blender -b --factory-startup --python-exit-code 1 -P port.py -- C3` with its ID. The script uses the shared TownMap blender/lib.py or the adjacent lib.py in the ZIP. Move the resulting PNG, blend and JSON into full/ before running `python audit.py` with bpy 4.5.17 and `python validate.py` with Pillow and ImageMagick 7 from this folder. Validation regenerates lod50.
