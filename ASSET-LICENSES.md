# Sources and licences of the art

What the pictures of the redrawn town and of the new interface are made of. The game itself is under the GNU General
Public License, version 3 (`gpl.txt`), and the pictures listed here as own work are released under the same licence.

## Own work

No third-party model, texture, brush, photograph or HDR sky is in any of these.

| What | Files | How it was made |
|---|---|---|
| The town map: terrain, streets, walls, bridge, river, harbour, fields, houses, trees, the buildings and their auras | `Resources/Themes/Default/TownMap` | Modelled by scripts and rendered in Blender (Cycles). All materials are procedural. Put together with `Docs&Tools/TownMap/make_town_map.py` |
| The pictures behind the main menu, loading and the windows | `main_menu*.jpg`, `menu_soft*.jpg` and `background.jpg` in `Resources/Themes/Default/Backdrops` | Rendered in Blender from the same models |
| The medallions of the map | `Resources/Themes/Default/Kit/medallion_*.png` | Drawn as SVG, rendered with Chromium |
| The icons of the temple, school, workshop, casino, theatre and prison | `b-temple`, `b-school`, `b-workshop`, `b-centre`, `b-studio` and `b-prison` in `Resources/Themes/Default/KitIcons` | Drawn as SVG, rendered with Chromium |
| The icon for a job that can make a girl pregnant | `pregnancy` in `Resources/Themes/Default/KitIcons` | Drawn as SVG, rendered with Chromium |

The models were built with the help of AI tools: the scripts that make them were written with AI assistants, and the
buildings follow concept pictures that were generated with an AI image model in ChatGPT. The concept pictures are not
part of the game or of this repository's releases; the game has only the renders of the models.

## Third-party files

| What | Files | Licence |
|---|---|---|
| Cinzel, a typeface | `Resources/Fonts/Cinzel-*.ttf` | SIL Open Font License 1.1 (`Resources/Fonts/Cinzel-OFL.txt`) |
| Inter, a typeface | `Resources/Fonts/Inter-*.ttf` | SIL Open Font License 1.1 (`Resources/Fonts/Inter-OFL.txt`) |

## Libraries in the game

The dialog windows are drawn by RmlUi 6.3 (MIT, `deps/RmlUi/LICENSE.txt`). Portions of the Windows version are copyright
© 2024 The FreeType Project (<https://freetype.org>), all rights reserved (FreeType License, `deps/freetype/FTL.TXT`). The
Windows package has both licences in its folder `Licenses`.

## Tools

These made the pictures; nothing of theirs is in the files: Blender 4.5 (GPL), Python with Pillow (MIT-CMU) and NumPy
(BSD), Chromium through Playwright (Apache 2.0).

## Not covered here

The older pictures that came with the original WhoreMaster (the girls, the items, and the backdrops of the buildings,
such as `Arena.png` and `Brothel1.jpg` to `Brothel6.jpg`) have no recorded source. This file makes no claim about them.
