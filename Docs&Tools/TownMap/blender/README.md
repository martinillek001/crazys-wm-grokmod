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

`town_map.py` lays the town out as the study of the new map decided (22 December), on about three times the area
of the old town (walls of 200 × 210 m), with houses only inside the walls:

| District | Lots | Houses |
|---|---|---|
| Rose Street | the Golden Rose, the two further brothel lots of the player (`brothel_6`, `brothel_7`), the clinic | rose plaster, dense |
| Upper Town | the town hall, the theatre (`studio`), the school, the player's house, the Noble Salon of a rival (`brothel_5`) | white villas, gardens and trees |
| Market | the temple and the bank on the north side of the square, the casino (`centre`), the shop, the Townhouse of a rival (`brothel_4`) | mixed, dense |
| Lower Town | the city gate, the prison, the arena, the workshop, the dive of a rival (`brothel_2`) | wooden shacks, densest |
| Harbour | the widest district, from the street behind the temple and the arena to the quay, where the east wall opens onto the river; the slave market and the Harbour Dive of a rival (`brothel_3`) | warehouses first, shacks |

Outside the walls there are only the farm and its fields, the forest, the roads and a broad river (about 54 m, as a
port town would stand on) with a long bridge on piers. The Harbour has three long piers, ships at two of them; one
more ship sails upriver. A ship is left out where its mast would hide a lot.

* `DISTRICTS` holds each district as an area and the street point where its name stands; `map_layout.json` gets them
  as `districts` (outline and label in map pixels), next to the lots. `DISTRICT_LOOK` says which houses each district
  is built of, how dense, and how many trees it has.
* `check_layout()` stops before the render if a lot lies on a street or on another lot.
* **The decor layer** (`--decor`): the background is drawn under the buildings, so a house or tree baked into it must
  not stand where it would hide a lot. With `--decor`, such a house or tree is not left out but listed in
  `map_layout.json` as `decor` (sprite, origin, scale, sort_y); the game draws it as a sprite in depth order with the
  buildings. The sprites are `buildings.py house_a … warehouse` and `tree_a … tree_d`. Without `--decor` the town is
  as sparse as before.
* The large houses (villas, warehouses) are placed in a pass of their own before the rest, else the small ones would
  leave them no room and the Harbour would be built of shacks.
* The temple, the workshop and the school of `buildings.py` are placeholders, built only from existing parts. This map
  is temporary: it is there to tune the rules of the five districts, and gets its final look later.

Rendering the stage 6a set (about 45 minutes on four cores, mostly the background):

```
for n in temple workshop school; do python buildings.py $n out/full/$n.png 64; done
for n in workshop school; do python aura.py $n out/auras 24; done
for n in house_a house_b house_c house_d house_e villa shack house_rose warehouse tree_a tree_b tree_c tree_d; do
    python buildings.py $n out/full/$n.png 32
done
python town_map.py out/map 16 20 --decor
python3 compose_map.py out/map <sprite dir> <aura dir> preview.png --districts ../../../Resources/Fonts/Inter-SemiBold.ttf
```

Every bpy primitive call gets slower as the scene grows, so `town_map.py` builds the prototypes of the houses, trees
and bushes first and then only instances them.
