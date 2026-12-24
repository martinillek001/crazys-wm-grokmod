# Velvet Crown · Terrain production 01

The owner approved the 64-sample background and W1 at `b4aa6fb`. The approved [map01](../map01) and W1 design remains separate. Git commit f1a5b2c records design approval. Production art is staged only. No changes to the game, layout, lot positions or vegetation assets.

## Outputs

- Open ground.blend or W1.blend in Blender 4.5.17 LTS. Both production scenes are self-contained. Their mesh data, cameras, material graphs and lights come from the approved files. Cycles uses 64 fixed samples, no adaptive sampling, and the original denoising settings.
- map_bg.png is an 8000 × 4240 RGB background at 20 px/m. map_bg.json contains the projection and origin. W1.png is a separate 1024 × 480 RGBA water study. The river already appears in the main image.
- runtime contains 40 full tiles, 12 half tiles and a quarter-size overview. The file names match the background section of make_town_map.py. This folder alone does not constitute a complete game theme.
- The portable download includes the offline Velvet_Crown.html viewer. It switches between the approved 8-sample design and the 64-sample render at the same zoom and position. Review data is local until exported.
- render_checks.json records input hashes, strip dimensions, file hashes and overlap errors. validation.json records texture dimensions, RGB errors and the contrast across each join. SHA256SUMS.txt covers this production directory except for itself and temporary parts.

## Provenance and rebuild

[Workflow run 51597856833](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51597856833) at a682fb2 renders ten horizontal strips with 64 pixels of overscan at internal edges. W1 and the editable production copies use the same Blender version locally. The source scenes are pinned by SHA-256 in produce.py. The artifacts expire, while the assembled outputs and editable files are stored in Git.

Use a disposable copy. In production01 run the following with bpy 4.5.17, Pillow, NumPy, ImageMagick 7 and Bash. The adjacent map01 input directory supplies the approved scenes and comparison JPEGs. Full-frame F12 renders may differ slightly near joins due to the neighborhood used by the denoiser.

```bash
sha256sum -c SHA256SUMS.txt
python produce.py sources
python produce.py W1
for n in {0..9}; do python produce.py "$n"; done
python assemble.py
bash export.sh
python verify.py ../review
```
