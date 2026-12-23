# Production review 03

**Awaiting review** · 23 December 2026 · [Approval ledger](../../OVERNIGHT_BATCH_STATUS.md) · [Approved assets](../../assets/README.md)

The designs have been approved. These five renders are separate from the approved production collection pending review. Each Blender 4.5.17 LTS scene includes its camera, lighting and materials. The Cycles CPU renders use 64 samples, AgX and Freestyle. The geometry, materials, lights and camera match the approved working scenes.

| Model | Revision | Scene | Master at 40 px/m | Runtime at 20 px/m |
| --- | --- | --- | --- | --- |
| U3 · Garden House | 0.2 | [Blender](full/U3.blend) | [784 × 624](full/U3.png) · [JSON](full/U3.json) | [392 × 312](lod50/U3.png) · [JSON](lod50/U3.json) |
| U4 · City Mansion | 0.3 | [Blender](full/U4.blend) | [848 × 608](full/U4.png) · [JSON](full/U4.json) | [424 × 304](lod50/U4.png) · [JSON](lod50/U4.json) |
| U5 · Grand Estate | 0.3 | [Blender](full/U5.blend) | [800 × 624](full/U5.png) · [JSON](full/U5.json) | [400 × 312](lod50/U5.png) · [JSON](lod50/U5.json) |
| M1 · Small Shop | 0.3 | [Blender](full/M1.blend) | [672 × 544](full/M1.png) · [JSON](full/M1.json) | [336 × 272](lod50/M1.png) · [JSON](lod50/M1.json) |
| M3 · Bakery | 0.3 | [Blender](full/M3.blend) | [672 × 496](full/M3.png) · [JSON](full/M3.json) | [336 × 248](lod50/M3.png) · [JSON](lod50/M3.json) |

Keep each transparent PNG with its matching JSON. The anchor in pixels is relative to the upper left of the original canvas. Save edits and renders to a new directory. All scenes opened with external scripts disabled and no external file dependencies. These houses have test footprints. In-game placement and occlusion have yet to be tested.

Run `sha256sum -c SHA256SUMS.txt` from this directory to verify all 25 files. The [render script](../../production/render_house.py) and [validator](../../production/validate_house.py) use the ledger snapshot at `adc66aa`.
