# Velvet Crown · Vegetation production 01

The owner approved all five production renders from b7005fc. The embedded scene status records the original export stage. The [approved designs](../v01) were rendered with 64 fixed samples in Blender 4.5.17 LTS using Cycles. See [the workflow run](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51627652707) and run.json for provenance. No game files changed. The gallery illustrates scale on sample terrain.

| ID | Model |
|---|---|
| E1 | Deciduous tree |
| E2 | Flowering cherry |
| E3 | Three cypresses |
| E4 | Weeping willow |
| E5 | Rose and wisteria pergola |

Use full/ for standalone Blender scenes and transparent PNG masters at 40 px/m. Use lod50/ for half-size RGBA sprites at 20 px/m. Each JSON gives the image size and ground anchor in pixels from the top left. Subtract anchor_px from the projected ground point to place the sprite. Keep fractional offsets until final placement. The shadow is included.

## Reproduction

Verify the delivered files with `sha256sum -c SHA256SUMS.txt` before rebuilding. Work in a copy with v01 alongside production01. Open a scene and press F12 to preview it. For automated export install bpy 4.5.17, Pillow, NumPy and ImageMagick 7. Run from production01.

```sh
for id in E1 E2 E3 E4 E5
do
  python -B produce.py "$id" || exit 1
done
python -B audit.py
python -B validate.py
```

The audit compares saved scenes against v01. Validation regenerates lod50 using Lanczos and checks dimensions, transparency, border alpha and silhouette overlap. Encoded files can differ between machines.
