# DEC-A2 · Street furniture studies

The owner approved the ten new designs on 2026-12-24. All eleven designs are approved. A2-1a is the approved street_lamp v0.2 with original bytes and a panel-based filename. Its Blender output path remains //street_lamp.png. All eleven scenes are independent. The team can place individual variants separately.

| Panel | Models in order |
|---|---|
| A2-1a, b, c | Triple lamp, single upright lantern, hanging lantern with masonry pier |
| A2-2a, b | Ornamental bench, plain bench |
| A2-3a, b, c | Rose urn, wisteria trough, terracotta rose pot |
| A2-4 | Open timber pergola with climbing wisteria |
| A2-5a, b | Stone balustrade, bronze fence with rose finials |

[Run 51664695217](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51664695217) rendered the ten new studies at 16 Cycles samples. See run.json for provenance and panels.json for the original sheet digest and crop rectangles in pixels from top left. Terrain positions illustrate scale only. Fine scrollwork loses definition at small sizes. Production and live placement remain pending.

Open any full/*.blend in Blender 4.5.17 LTS and press F12. Each full PNG is transparent at 40 px/m with a cast shadow. Use lod50 at 20 px/m. Subtract the matching JSON anchor_px from the projected ground point for the top left of each sprite.

Verify the delivered files with `sha256sum -c SHA256SUMS.txt`. To regenerate an individual new study in a disposable copy run `blender -b --factory-startup --python-exit-code 1 -P furnish.py -- A2-1b` with its ID. The script uses the shared TownMap blender/lib.py or the adjacent lib.py in the ZIP. Move the resulting PNG, blend and JSON into full/ before running `python audit.py` with bpy 4.5.17 and `python validate.py` with Pillow and ImageMagick 7 from this folder. Validation regenerates lod50.
