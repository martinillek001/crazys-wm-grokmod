# DEC-F · Terrain study 02

The owner approved all five surface designs at commit `0dab32b`. The original scene metadata records the review state at render time. Five independent material and scale studies, not seamless tiles or map placements. The building overlays in the offline review are existing approved lod50 images, not baked into the terrain. No changes to the game.

| Reference panel, left to right | Preview | Design | Scale example |
| --- | --- | --- | --- |
| F1 | [Plaza](F1.png) | Octagonal travertine, Greek key and smaller compass medallions | U1 |
| F2 | [Street](F2.png) | Two paving scales, drains and leaf litter | M1 |
| F3 | [Track](F3.png) | Deep wheel tracks with stony verges | L1 |
| F4 | [Quay](F4.png) | Pegged oak, knots, mooring lines and coiled hemp | H1 |
| F5 | [Meadow](F5.png) | Lupin groups, broad leaves and rock clusters | R1 |

Source sheet reviewed against references/DEC-F.png, SHA-256 `5de83d9c08284c55b9cf220c7889aa7c4db289fd356ef195ec5df00159a0e6d7`.

Each basename has an editable Blender scene, an RGB render and camera metadata. Open a .blend in Blender 4.5.17 LTS and render with F12. Cycles, 12 samples, orthographic 60/0/45 degrees, 512 × 320 at 20 px/m. World origin projects to (256,192). The fixed camera defines the study area. Geometry outside the frame is incomplete.

To rebuild, use a disposable copy with bpy 4.5.17 installed and run `python -B study.py F1` for one panel per process. This overwrites that panel's files. The generator loads the shared TownMap/blender/lib.py or the adjacent copy supplied in the ZIP. Check the original files before rebuilding with `sha256sum -c SHA256SUMS.txt`.
