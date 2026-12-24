# Terrain-only town background · approved design 01

The owner approved the surface map, river W1 and banks at `cdd479c`. Scene metadata reflects the state at render time. The visual baseline is [DEC-F v02](../v02) approved in 77c5937, including the F5 ground dressing. River W1 is a new extension of the water in F4. The geometry follows the shared town layout at 77c5937. No live resources, lots, buildings, standalone vegetation, props, bridge structure or walls are included.

## What to inspect

- Market paving uses octagonal slabs, perimeter inlays and compact medallions. Two existing streets have a formal finish.
- The street network is paved as a union, with shared junctions, curbs on exposed edges, gratings, different stone tones and accent courses. Setts snap to a 0.5 m grid. End details may therefore differ from layout limits by up to 0.25 m. Lot data is untouched.
- Parallel wheel tracks turn into the farm approach. Gravel, shoulders and dirt meet the south gate, farm boundary and eastern bridge approach. Straight street alignments and right-angle intersections follow the layout.
- The open waterfront has a timber surface and three plank pier decks. The bridge has a stone walking surface. Edge hardware and bridge architecture are separate later assets.
- Sixteen linked F5 patches with varying rotation and height share geometry. Lower ground cover is deliberately sparse at the 20 lots. The approved grass and flowers are part of the ground, with no separate vegetation set.
- River x=104..158 m follows the original embankments. W1.blend isolates the deep, shallow and ripple meshes in their original coordinates. W1.png shows a 12-sample RGBA detail. Run water.py after building ground.blend to reproduce both. It is static. No new river course or beach is proposed.

## Handoff

Open ground.blend in Blender 4.5.17 LTS for the complete editable scene. Camera and light match the sprite pipeline. map_bg.png is the continuous RGB master at 20 px/m and map_bg.json records its origin. These are review renders at 8 Cycles samples with denoising, not a 64-sample production sign-off. The five 848 px bands share the same camera and have 64 px overscan at internal edges. render.sh discards the overlap before joining. The background is continuous in world coordinates, not designed to repeat as a square texture.

The runtime directory follows the background names and dimensions in make_town_map.py. There are 40 full tiles, 12 half tiles and one 2000 × 1060 fallback. JPEG quality is 86 with 4:4:4 chroma. The game expects additional files including layout XML and sprites. Never replace the live theme with this directory. Keep the terrain when adding static details to the scene and avoid duplicating the base ground, river, pier decks or street geometry.

## Rebuild in a scratch copy

Use the repository's TownMap/blender library or put lib.py, town_map.py and buildings.py beside build.py as in the portable archive. Use Linux with Bash, ImageMagick 7, bpy 4.5.17, Pillow and NumPy.

1. Check the original files with `sha256sum -c SHA256SUMS.txt` before rebuilding.
2. Run `BPY_PYTHON=/path/to/bpy/python bash render.sh` in a disposable copy. It rewrites the scene, camera metadata, master, bands and zoom levels. Allow several GB of temporary space. Use `bash export.sh` to re-export only the JPEG levels from an existing master.
3. Run `python verify.py /path/to/review` to validate coverage, dimensions, band contrast and full-scale JPEG boundary errors against the lossless master. The report uses 8-bit RGB levels. The offline viewer embeds the exact 53 JPEGs. Review choices are held in memory until exported as JSON.

The current state of the approved F1–F5 designs is independent of this map. This branch is for review only.
