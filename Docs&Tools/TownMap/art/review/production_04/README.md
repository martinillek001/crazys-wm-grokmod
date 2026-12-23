# Production review 04

**Awaiting review** · 23 December 2026 · [Approval ledger](../../OVERNIGHT_BATCH_STATUS.md) · [Approved assets](../../assets/README.md)

The designs have been approved. These five renders are separate from the approved production collection pending review. Each Blender 4.5.17 LTS scene includes its camera, lighting and materials. The Cycles CPU renders use 64 samples, AgX and Freestyle. The geometry, materials, lights and camera match the approved working scenes.

| Model | Revision | Scene | Master at 40 px/m | Runtime at 20 px/m |
| --- | --- | --- | --- | --- |
| M4 · Tavern House | 0.3 | [Blender](full/M4.blend) | [704 × 576](full/M4.png) · [JSON](full/M4.json) | [352 × 288](lod50/M4.png) · [JSON](lod50/M4.json) |
| M5 · Corner House | 0.3 | [Blender](full/M5.blend) | [768 × 576](full/M5.png) · [JSON](full/M5.json) | [384 × 288](lod50/M5.png) · [JSON](lod50/M5.json) |
| M6 · Covered Stall House | 0.3 | [Blender](full/M6.blend) | [784 × 576](full/M6.png) · [JSON](full/M6.json) | [392 × 288](lod50/M6.png) · [JSON](lod50/M6.json) |
| L1 · Worker’s House | 0.3 | [Blender](full/L1.blend) | [512 × 400](full/L1.png) · [JSON](full/L1.json) | [256 × 200](lod50/L1.png) · [JSON](lod50/L1.json) |
| L2 · Tenement House | 0.2 | [Blender](full/L2.blend) | [720 × 544](full/L2.png) · [JSON](full/L2.json) | [360 × 272](lod50/L2.png) · [JSON](lod50/L2.json) |

Keep each transparent PNG with its matching JSON. The anchor in pixels is relative to the upper left of the original canvas. Save edits and renders to a new directory. All scenes opened with external scripts disabled and no external file dependencies. These houses have test footprints. In-game placement and occlusion have yet to be tested.

Run `sha256sum -c SHA256SUMS.txt` from this directory to verify all 25 files. The [render script](../../production/render_house.py) and [validator](../../production/validate_house.py) use the ledger snapshot at `9e9934b`.
