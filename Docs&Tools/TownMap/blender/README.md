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

## The town of five districts (stage 6a)

`town_map.py` lays the town out as the study of the new map decided (22 December):

| District | Lots |
|---|---|
| Rose Street | the Golden Rose, the two further brothel lots of the player (`brothel_6`, `brothel_7`), the clinic |
| Upper Town | the town hall, the theatre (`studio`), the school, the Noble Salon of a rival (`brothel_5`) |
| Market | the temple and the bank on the north side of the square, the casino (`centre`), the shop, the Townhouse of a rival (`brothel_4`) |
| Lower Town | the city gate, the prison, the arena, the workshop, the dive of a rival (`brothel_2`) |
| Harbour | the slave market and the Harbour Dive of a rival (`brothel_3`) on the quay, where the east wall opens onto the river |

`DISTRICTS` holds each district as an area and the street point where its name stands; `map_layout.json` gets them as
`districts` (outline and label in map pixels), next to the lots. `check_layout()` stops before the render if a lot
lies on a street or on another lot.

The temple, the workshop and the school of `buildings.py` are placeholders, built only from existing parts. This map
is temporary: it is there to tune the rules of the five districts, and gets its final look later.

Rendering the stage 6a set (about 25 minutes on four cores):

```
for n in temple workshop school; do python buildings.py $n out/full/$n.png 64; done
for n in workshop school; do python aura.py $n out/auras 24; done
python town_map.py out/map 16 20
python3 compose_map.py out/map <sprite dir> <aura dir> preview.png --districts ../../../Resources/Fonts/Inter-SemiBold.ttf
```
