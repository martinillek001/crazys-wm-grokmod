# Velvet Crown · Town assets

**58 distinct assets** · 56 buildings and two props. Start with the [17 approved production scenes](production/full). The [56 approved design scenes](designs/full) include 54 buildings, a fountain and a three-light street lamp. Fifteen buildings have both a design and a production scene. Those versions retain different sampling settings. There are 73 Blender files in total.

## Open or edit a model

1. Download the desired `.blend` using GitHub's **Download raw file** button or check out this folder. Blender 4.5.17 LTS opened every scene with script execution disabled and found no unpacked external dependencies. Materials, lights and cameras are in the file. No extra add-on, LFS client or source image collection is needed.
2. Open a copy in Blender. For example, [R2](production/full/R2.blend) is the Rose Street house with the striped awning. Use the active camera and F12 to preview it. Preserve the camera and transparent canvas if reusing the supplied anchor.
3. Save edits and renders to a new directory. The two original pilots have historical output paths on a CI runner. Other scenes can point to the PNG next to the file. **Choose a new output path before writing a render.** The original approved files retain their exact bytes, including historical review fields. The approval dates in [catalog.json](catalog.json) take precedence over earlier candidate labels inside scenes.

To get just the asset collection from GitHub with a recent Git client, run these commands from a new working directory.

```sh
git clone --branch art/town-redesign --single-branch --depth 1 --filter=blob:none --sparse https://github.com/martinillek001/crazys-wm-grokmod.git velvet-crown
cd velvet-crown
git sparse-checkout set 'Docs&Tools/TownMap/art/assets'
cd 'Docs&Tools/TownMap/art/assets'
```

## Use the artwork

| Directory | Contents |
| --- | --- |
| [production/full](production/full) | Approved production scenes at 64 samples, transparent master PNGs and matching JSON at 40 px/m |
| [production/lod50](production/lod50) | Approved runtime PNGs and matching JSON at 20 px/m |
| [designs/full](designs/full) | Approved working scenes at 16 or 24 samples, design renders and matching JSON |
| [designs/lod50](designs/lod50) | Half-size design previews and matching JSON for scale checks |
| [Owned](production/aura_owned) and [for sale](production/aura_free) | Golden Rose I ownership overlays in both sizes |
| [Owned designs](designs/aura_owned/full) and [for-sale designs](designs/aura_free/full) | Full-size overlays for applicable working designs |

Use the same ID and resolution for a PNG and its JSON. Half-size JSON for designs and both pilots is derived from the master by halving pixel dimensions, pixel anchors and pixels per metre. World-space values stay unchanged. For example, draw the top left of an untrimmed sprite at `(origin_x - anchor_px[0], origin_y - anchor_px[1])`. The anchor is measured from the top left in pixels. The alpha channel is straight. Draw a selected overlay over its matching sprite at the same position. Each overlay is a separate image.

The [catalog](catalog.json) uses paths relative to this directory. Each record includes its stage, ID, district, revision, approval date, source commit, samples, files and available plot information. Use the production record when both stages exist. The design-only entries comprise 39 buildings and two props. Design approval does not grant production approval. Unapproved revisions and the flowering tree are excluded.

The production directories are a partial handoff. The game exporter reads the master JSON and halves the anchor itself. Map placement, depth sorting, occlusion and integration are separate steps. Match establishment tiers to their catalog lot IDs explicitly, for example `golden_rose_tier_01` to `golden_rose`. Decorative houses have test footprints. No game files are changed by opening or checking this package.

## Verify the download

From this directory, the first command verifies [SHA-256 checksums](SHA256SUMS.txt), PNG headers and anchors with standard Python 3. The second also reopens the scenes in a fresh background Blender process. Neither command renders or modifies assets.

```sh
python3 verify.py
blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python verify.py -- --scenes
```

## Scene index

The links below point to editable scenes and full renders. Click a thumbnail to open the half-size image. The catalog pairs each image with metadata.

### Production

| Preview | Model | District | Revision | Files |
| --- | --- | --- | --- | --- |
| [<img src="production/lod50/golden_rose_tier_01.png" alt="golden_rose_tier_01" width="112">](production/lod50/golden_rose_tier_01.png) | `golden_rose_tier_01` · The Golden Rose / Humble House | Rose Street | v02 | [Blender](production/full/golden_rose_tier_01.blend) · [PNG](production/full/golden_rose_tier_01.png) · [JSON](production/full/golden_rose_tier_01.json) |
| [<img src="production/lod50/H4.png" alt="H4" width="112">](production/lod50/H4.png) | `H4` · Warehouse House | Harbour | v03 | [Blender](production/full/H4.blend) · [PNG](production/full/H4.png) · [JSON](production/full/H4.json) |
| [<img src="production/lod50/L4.png" alt="L4" width="112">](production/lod50/L4.png) | `L4` · Add-on House | Lower Town | v02 | [Blender](production/full/L4.blend) · [PNG](production/full/L4.png) · [JSON](production/full/L4.json) |
| [<img src="production/lod50/M2.png" alt="M2" width="112">](production/lod50/M2.png) | `M2` · Arcaded House | Market | v03 | [Blender](production/full/M2.blend) · [PNG](production/full/M2.png) · [JSON](production/full/M2.json) |
| [<img src="production/lod50/R1.png" alt="R1" width="112">](production/lod50/R1.png) | `R1` · Townhouse | Rose Street | v02 | [Blender](production/full/R1.blend) · [PNG](production/full/R1.png) · [JSON](production/full/R1.json) |
| [<img src="production/lod50/R2.png" alt="R2" width="112">](production/lod50/R2.png) | `R2` · Street House | Rose Street | v02 | [Blender](production/full/R2.blend) · [PNG](production/full/R2.png) · [JSON](production/full/R2.json) |
| [<img src="production/lod50/R3.png" alt="R3" width="112">](production/lod50/R3.png) | `R3` · City House | Rose Street | v04 | [Blender](production/full/R3.blend) · [PNG](production/full/R3.png) · [JSON](production/full/R3.json) |
| [<img src="production/lod50/R4.png" alt="R4" width="112">](production/lod50/R4.png) | `R4` · Terrace House | Rose Street | v04 | [Blender](production/full/R4.blend) · [PNG](production/full/R4.png) · [JSON](production/full/R4.json) |
| [<img src="production/lod50/R5.png" alt="R5" width="112">](production/lod50/R5.png) | `R5` · Corner House | Rose Street | v03 | [Blender](production/full/R5.blend) · [PNG](production/full/R5.png) · [JSON](production/full/R5.json) |
| [<img src="production/lod50/U1.png" alt="U1" width="112">](production/lod50/U1.png) | `U1` · Noble Villa | Upper Town | v02 | [Blender](production/full/U1.blend) · [PNG](production/full/U1.png) · [JSON](production/full/U1.json) |
| [<img src="production/lod50/U2.png" alt="U2" width="112">](production/lod50/U2.png) | `U2` · Town Residence | Upper Town | v02 | [Blender](production/full/U2.blend) · [PNG](production/full/U2.png) · [JSON](production/full/U2.json) |
| [<img src="production/lod50/temple.png" alt="temple" width="112">](production/lod50/temple.png) | `temple` · Temple | Market | v02 | [Blender](production/full/temple.blend) · [PNG](production/full/temple.png) · [JSON](production/full/temple.json) |

### Working designs

| Preview | Model | District | Revision | Files |
| --- | --- | --- | --- | --- |
| [<img src="designs/lod50/brothel_3_tier_01.png" alt="brothel_3_tier_01" width="112">](designs/lod50/brothel_3_tier_01.png) | `brothel_3_tier_01` · The Blue Anchor / Dockside Dive | Harbour | v02 | [Blender](designs/full/brothel_3_tier_01.blend) · [PNG](designs/full/brothel_3_tier_01.png) · [JSON](designs/full/brothel_3_tier_01.json) |
| [<img src="designs/lod50/brothel_3_tier_02.png" alt="brothel_3_tier_02" width="112">](designs/lod50/brothel_3_tier_02.png) | `brothel_3_tier_02` · The Blue Anchor / Established | Harbour | v03 | [Blender](designs/full/brothel_3_tier_02.blend) · [PNG](designs/full/brothel_3_tier_02.png) · [JSON](designs/full/brothel_3_tier_02.json) |
| [<img src="designs/lod50/brothel_3_tier_03.png" alt="brothel_3_tier_03" width="112">](designs/lod50/brothel_3_tier_03.png) | `brothel_3_tier_03` · The Blue Anchor / Renowned | Harbour | v03 | [Blender](designs/full/brothel_3_tier_03.blend) · [PNG](designs/full/brothel_3_tier_03.png) · [JSON](designs/full/brothel_3_tier_03.json) |
| [<img src="designs/lod50/brothel_2_tier_01.png" alt="brothel_2_tier_01" width="112">](designs/lod50/brothel_2_tier_01.png) | `brothel_2_tier_01` · The Broken Silk / Dive | Lower Town | v02 | [Blender](designs/full/brothel_2_tier_01.blend) · [PNG](designs/full/brothel_2_tier_01.png) · [JSON](designs/full/brothel_2_tier_01.json) |
| [<img src="designs/lod50/brothel_2_tier_02.png" alt="brothel_2_tier_02" width="112">](designs/lod50/brothel_2_tier_02.png) | `brothel_2_tier_02` · The Broken Silk / Established | Lower Town | v02 | [Blender](designs/full/brothel_2_tier_02.blend) · [PNG](designs/full/brothel_2_tier_02.png) · [JSON](designs/full/brothel_2_tier_02.json) |
| [<img src="designs/lod50/brothel_2_tier_03.png" alt="brothel_2_tier_03" width="112">](designs/lod50/brothel_2_tier_03.png) | `brothel_2_tier_03` · The Broken Silk / Notorious | Lower Town | v04 | [Blender](designs/full/brothel_2_tier_03.blend) · [PNG](designs/full/brothel_2_tier_03.png) · [JSON](designs/full/brothel_2_tier_03.json) |
| [<img src="designs/lod50/brothel_4_tier_01.png" alt="brothel_4_tier_01" width="112">](designs/lod50/brothel_4_tier_01.png) | `brothel_4_tier_01` · The Gilded Veil / Backroom House | Market | v02 | [Blender](designs/full/brothel_4_tier_01.blend) · [PNG](designs/full/brothel_4_tier_01.png) · [JSON](designs/full/brothel_4_tier_01.json) |
| [<img src="designs/lod50/brothel_4_tier_02.png" alt="brothel_4_tier_02" width="112">](designs/lod50/brothel_4_tier_02.png) | `brothel_4_tier_02` · The Gilded Veil / Established | Market | v02 | [Blender](designs/full/brothel_4_tier_02.blend) · [PNG](designs/full/brothel_4_tier_02.png) · [JSON](designs/full/brothel_4_tier_02.json) |
| [<img src="designs/lod50/brothel_4_tier_03.png" alt="brothel_4_tier_03" width="112">](designs/lod50/brothel_4_tier_03.png) | `brothel_4_tier_03` · The Gilded Veil / Premier House | Market | v02 | [Blender](designs/full/brothel_4_tier_03.blend) · [PNG](designs/full/brothel_4_tier_03.png) · [JSON](designs/full/brothel_4_tier_03.json) |
| [<img src="designs/lod50/golden_rose_tier_02.png" alt="golden_rose_tier_02" width="112">](designs/lod50/golden_rose_tier_02.png) | `golden_rose_tier_02` · The Golden Rose / Flourishing | Rose Street | v02 | [Blender](designs/full/golden_rose_tier_02.blend) · [PNG](designs/full/golden_rose_tier_02.png) · [JSON](designs/full/golden_rose_tier_02.json) |
| [<img src="designs/lod50/golden_rose_tier_03.png" alt="golden_rose_tier_03" width="112">](designs/lod50/golden_rose_tier_03.png) | `golden_rose_tier_03` · The Golden Rose / The Golden Rose | Rose Street | v03 | [Blender](designs/full/golden_rose_tier_03.blend) · [PNG](designs/full/golden_rose_tier_03.png) · [JSON](designs/full/golden_rose_tier_03.json) |
| [<img src="designs/lod50/brothel_5_tier_01.png" alt="brothel_5_tier_01" width="112">](designs/lod50/brothel_5_tier_01.png) | `brothel_5_tier_01` · The Violet Salon / Modest Salon | Upper Town | v02 | [Blender](designs/full/brothel_5_tier_01.blend) · [PNG](designs/full/brothel_5_tier_01.png) · [JSON](designs/full/brothel_5_tier_01.json) |
| [<img src="designs/lod50/brothel_5_tier_02.png" alt="brothel_5_tier_02" width="112">](designs/lod50/brothel_5_tier_02.png) | `brothel_5_tier_02` · The Violet Salon / Established Salon | Upper Town | v02 | [Blender](designs/full/brothel_5_tier_02.blend) · [PNG](designs/full/brothel_5_tier_02.png) · [JSON](designs/full/brothel_5_tier_02.json) |
| [<img src="designs/lod50/brothel_5_tier_03.png" alt="brothel_5_tier_03" width="112">](designs/lod50/brothel_5_tier_03.png) | `brothel_5_tier_03` · The Violet Salon / Noble Salon | Upper Town | v02 | [Blender](designs/full/brothel_5_tier_03.blend) · [PNG](designs/full/brothel_5_tier_03.png) · [JSON](designs/full/brothel_5_tier_03.json) |
| [<img src="designs/lod50/H1.png" alt="H1" width="112">](designs/lod50/H1.png) | `H1` · Fisherman’s House | Harbour | v03 | [Blender](designs/full/H1.blend) · [PNG](designs/full/H1.png) · [JSON](designs/full/H1.json) |
| [<img src="designs/lod50/H2.png" alt="H2" width="112">](designs/lod50/H2.png) | `H2` · Dockhouse | Harbour | v03 | [Blender](designs/full/H2.blend) · [PNG](designs/full/H2.png) · [JSON](designs/full/H2.json) |
| [<img src="designs/lod50/H3.png" alt="H3" width="112">](designs/lod50/H3.png) | `H3` · Seaside House | Harbour | v03 | [Blender](designs/full/H3.blend) · [PNG](designs/full/H3.png) · [JSON](designs/full/H3.json) |
| [<img src="designs/lod50/H4.png" alt="H4" width="112">](designs/lod50/H4.png) | `H4` · Warehouse House | Harbour | v03 | [Blender](designs/full/H4.blend) · [PNG](designs/full/H4.png) · [JSON](designs/full/H4.json) |
| [<img src="designs/lod50/H5.png" alt="H5" width="112">](designs/lod50/H5.png) | `H5` · Pier Building | Harbour | v03 | [Blender](designs/full/H5.blend) · [PNG](designs/full/H5.png) · [JSON](designs/full/H5.json) |
| [<img src="designs/lod50/L1.png" alt="L1" width="112">](designs/lod50/L1.png) | `L1` · Worker’s House | Lower Town | v03 | [Blender](designs/full/L1.blend) · [PNG](designs/full/L1.png) · [JSON](designs/full/L1.json) |
| [<img src="designs/lod50/L2.png" alt="L2" width="112">](designs/lod50/L2.png) | `L2` · Tenement House | Lower Town | v02 | [Blender](designs/full/L2.blend) · [PNG](designs/full/L2.png) · [JSON](designs/full/L2.json) |
| [<img src="designs/lod50/L3.png" alt="L3" width="112">](designs/lod50/L3.png) | `L3` · Old Townhouse | Lower Town | v03 | [Blender](designs/full/L3.blend) · [PNG](designs/full/L3.png) · [JSON](designs/full/L3.json) |
| [<img src="designs/lod50/L4.png" alt="L4" width="112">](designs/lod50/L4.png) | `L4` · Add-on House | Lower Town | v02 | [Blender](designs/full/L4.blend) · [PNG](designs/full/L4.png) · [JSON](designs/full/L4.json) |
| [<img src="designs/lod50/L5.png" alt="L5" width="112">](designs/lod50/L5.png) | `L5` · Town Block | Lower Town | v02 | [Blender](designs/full/L5.blend) · [PNG](designs/full/L5.png) · [JSON](designs/full/L5.json) |
| [<img src="designs/lod50/M1.png" alt="M1" width="112">](designs/lod50/M1.png) | `M1` · Small Shop | Market | v03 | [Blender](designs/full/M1.blend) · [PNG](designs/full/M1.png) · [JSON](designs/full/M1.json) |
| [<img src="designs/lod50/M2.png" alt="M2" width="112">](designs/lod50/M2.png) | `M2` · Arcaded House | Market | v03 | [Blender](designs/full/M2.blend) · [PNG](designs/full/M2.png) · [JSON](designs/full/M2.json) |
| [<img src="designs/lod50/M3.png" alt="M3" width="112">](designs/lod50/M3.png) | `M3` · Bakery | Market | v03 | [Blender](designs/full/M3.blend) · [PNG](designs/full/M3.png) · [JSON](designs/full/M3.json) |
| [<img src="designs/lod50/M4.png" alt="M4" width="112">](designs/lod50/M4.png) | `M4` · Tavern House | Market | v03 | [Blender](designs/full/M4.blend) · [PNG](designs/full/M4.png) · [JSON](designs/full/M4.json) |
| [<img src="designs/lod50/M5.png" alt="M5" width="112">](designs/lod50/M5.png) | `M5` · Corner House | Market | v03 | [Blender](designs/full/M5.blend) · [PNG](designs/full/M5.png) · [JSON](designs/full/M5.json) |
| [<img src="designs/lod50/M6.png" alt="M6" width="112">](designs/lod50/M6.png) | `M6` · Covered Stall House | Market | v03 | [Blender](designs/full/M6.blend) · [PNG](designs/full/M6.png) · [JSON](designs/full/M6.json) |
| [<img src="designs/lod50/R1.png" alt="R1" width="112">](designs/lod50/R1.png) | `R1` · Townhouse | Rose Street | v02 | [Blender](designs/full/R1.blend) · [PNG](designs/full/R1.png) · [JSON](designs/full/R1.json) |
| [<img src="designs/lod50/R2.png" alt="R2" width="112">](designs/lod50/R2.png) | `R2` · Street House | Rose Street | v02 | [Blender](designs/full/R2.blend) · [PNG](designs/full/R2.png) · [JSON](designs/full/R2.json) |
| [<img src="designs/lod50/R3.png" alt="R3" width="112">](designs/lod50/R3.png) | `R3` · City House | Rose Street | v04 | [Blender](designs/full/R3.blend) · [PNG](designs/full/R3.png) · [JSON](designs/full/R3.json) |
| [<img src="designs/lod50/R4.png" alt="R4" width="112">](designs/lod50/R4.png) | `R4` · Terrace House | Rose Street | v04 | [Blender](designs/full/R4.blend) · [PNG](designs/full/R4.png) · [JSON](designs/full/R4.json) |
| [<img src="designs/lod50/R5.png" alt="R5" width="112">](designs/lod50/R5.png) | `R5` · Corner House | Rose Street | v03 | [Blender](designs/full/R5.blend) · [PNG](designs/full/R5.png) · [JSON](designs/full/R5.json) |
| [<img src="designs/lod50/U1.png" alt="U1" width="112">](designs/lod50/U1.png) | `U1` · Noble Villa | Upper Town | v02 | [Blender](designs/full/U1.blend) · [PNG](designs/full/U1.png) · [JSON](designs/full/U1.json) |
| [<img src="designs/lod50/U2.png" alt="U2" width="112">](designs/lod50/U2.png) | `U2` · Town Residence | Upper Town | v02 | [Blender](designs/full/U2.blend) · [PNG](designs/full/U2.png) · [JSON](designs/full/U2.json) |
| [<img src="designs/lod50/U3.png" alt="U3" width="112">](designs/lod50/U3.png) | `U3` · Garden House | Upper Town | v02 | [Blender](designs/full/U3.blend) · [PNG](designs/full/U3.png) · [JSON](designs/full/U3.json) |
| [<img src="designs/lod50/U4.png" alt="U4" width="112">](designs/lod50/U4.png) | `U4` · City Mansion | Upper Town | v03 | [Blender](designs/full/U4.blend) · [PNG](designs/full/U4.png) · [JSON](designs/full/U4.json) |
| [<img src="designs/lod50/U5.png" alt="U5" width="112">](designs/lod50/U5.png) | `U5` · Grand Estate | Upper Town | v03 | [Blender](designs/full/U5.blend) · [PNG](designs/full/U5.png) · [JSON](designs/full/U5.json) |
| [<img src="designs/lod50/slave_market.png" alt="slave_market" width="112">](designs/lod50/slave_market.png) | `slave_market` · Slave Market | Harbour | v03 | [Blender](designs/full/slave_market.blend) · [PNG](designs/full/slave_market.png) · [JSON](designs/full/slave_market.json) |
| [<img src="designs/lod50/arena.png" alt="arena" width="112">](designs/lod50/arena.png) | `arena` · Arena | Lower Town | v02 | [Blender](designs/full/arena.blend) · [PNG](designs/full/arena.png) · [JSON](designs/full/arena.json) |
| [<img src="designs/lod50/city_gate.png" alt="city_gate" width="112">](designs/lod50/city_gate.png) | `city_gate` · City Gate | Lower Town | v02 | [Blender](designs/full/city_gate.blend) · [PNG](designs/full/city_gate.png) · [JSON](designs/full/city_gate.json) |
| [<img src="designs/lod50/prison.png" alt="prison" width="112">](designs/lod50/prison.png) | `prison` · Prison | Lower Town | v02 | [Blender](designs/full/prison.blend) · [PNG](designs/full/prison.png) · [JSON](designs/full/prison.json) |
| [<img src="designs/lod50/workshop.png" alt="workshop" width="112">](designs/lod50/workshop.png) | `workshop` · Workshop | Lower Town | v02 | [Blender](designs/full/workshop.blend) · [PNG](designs/full/workshop.png) · [JSON](designs/full/workshop.json) |
| [<img src="designs/lod50/bank.png" alt="bank" width="112">](designs/lod50/bank.png) | `bank` · Bank | Market | v04 | [Blender](designs/full/bank.blend) · [PNG](designs/full/bank.png) · [JSON](designs/full/bank.json) |
| [<img src="designs/lod50/centre.png" alt="centre" width="112">](designs/lod50/centre.png) | `centre` · Casino | Market | v02 | [Blender](designs/full/centre.blend) · [PNG](designs/full/centre.png) · [JSON](designs/full/centre.json) |
| [<img src="designs/lod50/shop.png" alt="shop" width="112">](designs/lod50/shop.png) | `shop` · Shop | Market | v04 | [Blender](designs/full/shop.blend) · [PNG](designs/full/shop.png) · [JSON](designs/full/shop.json) |
| [<img src="designs/lod50/farm.png" alt="farm" width="112">](designs/lod50/farm.png) | `farm` · Farm | Outside the walls | v02 | [Blender](designs/full/farm.blend) · [PNG](designs/full/farm.png) · [JSON](designs/full/farm.json) |
| [<img src="designs/lod50/clinic.png" alt="clinic" width="112">](designs/lod50/clinic.png) | `clinic` · Clinic | Rose Street | v02 | [Blender](designs/full/clinic.blend) · [PNG](designs/full/clinic.png) · [JSON](designs/full/clinic.json) |
| [<img src="designs/lod50/player_house.png" alt="player_house" width="112">](designs/lod50/player_house.png) | `player_house` · Player House | Upper Town | v03 | [Blender](designs/full/player_house.blend) · [PNG](designs/full/player_house.png) · [JSON](designs/full/player_house.json) |
| [<img src="designs/lod50/school.png" alt="school" width="112">](designs/lod50/school.png) | `school` · School | Upper Town | v02 | [Blender](designs/full/school.blend) · [PNG](designs/full/school.png) · [JSON](designs/full/school.json) |
| [<img src="designs/lod50/studio.png" alt="studio" width="112">](designs/lod50/studio.png) | `studio` · Theatre | Upper Town | v03 | [Blender](designs/full/studio.blend) · [PNG](designs/full/studio.png) · [JSON](designs/full/studio.json) |
| [<img src="designs/lod50/town_hall.png" alt="town_hall" width="112">](designs/lod50/town_hall.png) | `town_hall` · Town Hall | Upper Town | v02 | [Blender](designs/full/town_hall.blend) · [PNG](designs/full/town_hall.png) · [JSON](designs/full/town_hall.json) |
| [<img src="designs/lod50/fountain.png" alt="fountain" width="112">](designs/lod50/fountain.png) | `fountain` · Fountain | Market | v02 | [Blender](designs/full/fountain.blend) · [PNG](designs/full/fountain.png) · [JSON](designs/full/fountain.json) |
| [<img src="designs/lod50/street_lamp.png" alt="street_lamp" width="112">](designs/lod50/street_lamp.png) | `street_lamp` · Street lamp | Town | v02 | [Blender](designs/full/street_lamp.blend) · [PNG](designs/full/street_lamp.png) · [JSON](designs/full/street_lamp.json) |
