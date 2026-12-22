# Town map sources (Blender)

The town map of Velvet Crown is rendered in Blender (Cycles) from these scripts. They build the 3D scene in Python,
so the whole map can be rebuilt from scratch.

| Script | What it makes |
|---|---|
| `lib.py` | materials, building parts (walls, roofs, windows, towers, lamps, trees…) and the camera and light setup |
| `buildings.py` | one building sprite per run: `buildings.py <name> <out.png> <samples>` (also writes `<out>.json` with the anchor) |
| `aura.py` | the gold and blue ownership auras of a building: `aura.py <name> <out dir> <samples> [--sprite]` |
| `town_map.py` | the map background and `map_layout.json`, where every lot sits: `town_map.py <out dir> <samples> [px per metre]` |
| `compose_map.py` | a preview of the map as the game draws it: `compose_map.py <map dir> <sprite dir> <aura dir> <out.png>` |

`../make_town_map.py` then cuts the renders into the tiles, sprites and `town_map.xml` of `Resources/Themes/Default/TownMap`.

## Running

The scripts need Blender's Python module. Blender itself is not needed: `pip install bpy==5.3.1` into a Python 3.13
virtual environment is enough. Run every script with that Python, from this folder.

All renders use the same orthographic camera (60° / 0° / 45°, a 2:1 isometric view) and the same sun, so the sprites
and the background fit together. Sprites are rendered at 40 px per metre; the map background at 20 px per metre, the
scale of the game's zoom 1, where the game draws the sprites at half size.

The final sprites were rendered with 64 samples; a quick test render needs 8 to 16.
