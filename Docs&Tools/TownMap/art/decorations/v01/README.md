# DEC-A1 · Fountains, pavilion and statues

These are 16-sample design previews. All five designs are approved. A2–A5 received owner approval on 2026-12-24. No production or game placement is implied.

| Panel | Design | Source |
|---|---|---|
| A1 | Grand fountain | Approved fountain v0.2 copied unchanged from assets/designs/full with A1 filenames |
| A2 | Open garden pavilion | Eight fluted columns, enamel cupola, wisteria and roses |
| A3 | Statue fountain | Seated water bearer pouring from a tilted amphora |
| A4 | Lion | Recumbent guardian on a laurel plinth |
| A5 | Hero | Standing knight with mantle and sword |

[Blender workflow](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51654850979) generated A2–A5. See run.json for the source revision and archive digests. Original panel coordinates are in pixels from the top left of DEC-A1.png. The gallery uses illustrative terrain positions. Fine facial features soften at 20 px/m.

Open any full/*.blend with Blender 4.5.17 LTS and press F12. The scenes have no external dependencies. A1 retains the original output name fountain.png. PNGs contain a transparent shadow. Subtract the matching JSON anchor_px from the projected ground point at 40 px/m for full or 20 px/m for lod50.

Check the delivered files with `sha256sum -c SHA256SUMS.txt`. To rebuild A2–A5 in a disposable copy, run `blender -b --factory-startup --python-exit-code 1 -P carve.py -- A2` for each ID. The script reads the shared TownMap blender/lib.py or the adjacent lib.py included in the ZIP. Move each rebuilt PNG, JSON and blend into full/ before running `python validate.py` with Pillow and ImageMagick 7 to regenerate lod50.
