# Velvet Crown | Overnight review

**BUILDING_PRODUCTION_APPROVED** · 56 approved building renders including both pilots and three separate prop studies · 146 working revisions

## Approved asset handoff · 2026-12-24

Martin requested the [portable collection](assets/README.md) in Git. Its [catalog](assets/catalog.json) covers the 56 approved working scenes and 56 production scenes, including Golden Rose I and Temple. 54 buildings have both versions. All 112 scenes open in Blender 4.5.17 LTS without external dependencies. Historical workspace paths below identify the original builds. Series 03 is approved. Game integration remains separate.

## Production review 05 · APPROVED

Martin authorized overnight production of all remaining buildings after approval of series 04. There are 56 approved production renders and [34 awaiting review](review/production_05). No buildings remain unrendered. No changes were made to the game.

All 34 approved scenes were rendered in local Blender 4.5.17 LTS, Cycles CPU at 64 samples, AgX and Freestyle. The 21 eligible properties retain both validated 24-sample overlays. Runtime sprites without overlays total 33,060,864 decoded RGBA bytes across all variants. This does not measure live memory use. Placement and occlusion remain untested.

Render snapshot `0ae0b08`, validator `819c1b4`, candidate collection `90ccb6b`. The [ledger](OVERNIGHT_BATCH_STATUS.json) records per-file digests. The offline gallery is `/workspace/Production_05/Velvet_Crown.html` and the verified bundle is `/workspace/Velvet_Crown_Production_05.zip`. SHA-256 `90ae5df561dbfd49f5bdd36ef8f7fc26dff761eecc2dcc12227c3b3903b55b27`.

## Production review 04 · Five houses · APPROVED

All 56 building designs are approved. Martin approved all five production renders at `e8c37e2` on 2026-12-23 and authorized overnight production of the remaining 34.

| ID | Model | Revision | Master (px) | Runtime (px) | Runtime anchor (px) | RGBA bytes |
|---|---|---|---:|---:|---:|---:|
| M4 | Tavern House | 0.3 | 704 × 576 | 352 × 288 | (7.5, 201.7) | 405,504 |
| M5 | Corner House | 0.3 | 768 × 576 | 384 × 288 | (24.2, 204.3) | 442,368 |
| M6 | Covered Stall House | 0.3 | 784 × 576 | 392 × 288 | (19.7, 201.85) | 451,584 |
| L1 | Worker’s House | 0.3 | 512 × 400 | 256 × 200 | (15.3, 145.1) | 204,800 |
| L2 | Tenement House | 0.2 | 720 × 544 | 360 × 272 | (17.0, 201.55) | 391,680 |

The three Market houses use the approved smaller windows. L1 retains one small side window and L2 its timber balcony.

Local Blender 4.5.17 LTS, Cycles CPU, AgX, 64 samples. Render script at `23263ec`, validator at `967a0cb`. Reopened scenes match their approved geometry, face materials, lighting and camera. Each 40 px/m master and 20 px/m runtime PNG uses straight alpha and retains its approved anchor. The five runtime sprites use 1,895,936 decoded RGBA bytes. These decorative houses use test footprints and have no ownership overlays. Map placement, occlusion and game integration remain untested.

Review in `/workspace/Production_04/Velvet_Crown.html` with the original panels and preview scales. Bundle in `/workspace/Velvet_Crown_Production_04.zip`. It includes approved inputs, render sources, output scenes, PNGs, metadata, validation reports and checksums. Approved files are in assets/production.

## Production review 03 · Five houses · APPROVED

All 56 building designs are approved. Martin approved all five renders from commit `7166e79` on 2026-12-23. There are 17 approved renders and 39 remaining.

| ID | Model | Revision | Master (px) | Runtime (px) | Runtime anchor (px) | RGBA bytes |
|---|---|---|---:|---:|---:|---:|
| U3 | Garden House | 0.2 | 784 × 624 | 392 × 312 | (9.15, 204.2) | 489,216 |
| U4 | City Mansion | 0.3 | 848 × 608 | 424 × 304 | (24.95, 210.45) | 515,584 |
| U5 | Grand Estate | 0.3 | 800 × 624 | 400 × 312 | (12.0, 225.2) | 499,200 |
| M1 | Small Shop | 0.3 | 672 × 544 | 336 × 272 | (24.4, 199.75) | 365,568 |
| M3 | Bakery | 0.3 | 672 × 496 | 336 × 248 | (19.5, 169.65) | 333,312 |

U3 retains its garden fountain and U4 its smaller upstairs windows. U5 keeps the raised windows and detailed cornice. M1 uses the smaller panes, and M3 keeps the masonry oven and teal canopy.

Local Blender 4.5.17 LTS, Cycles CPU, AgX, 64 samples. Render script at `23263ec`, validator at `967a0cb`. Reopened scenes match their approved geometry, face materials, lighting and camera. Each 40 px/m master and 20 px/m runtime PNG uses straight alpha and retains its approved anchor. The five runtime sprites use 2,202,880 decoded RGBA bytes. These decorative houses use test footprints and have no ownership overlays. Map placement, occlusion and game integration remain untested.

Review in `/workspace/Production_03/Velvet_Crown.html` with the original panels and preview scales. Bundle in `/workspace/Velvet_Crown_Production_03.zip`. It includes approved inputs, render sources, output scenes, PNGs, metadata, validation reports and checksums. Approved scenes and sprites are under `assets/production`.

## Production review 02 · Five houses · APPROVED

All 56 building designs are approved. Martin approved all five production renders in series 02 on 2026-12-23 and paused further work. Twelve final renders are now approved, including both pilots and series 01. There are 44 left to render. The ledger supersedes the original review labels in the unchanged ZIP.

| ID | Model | Revision | Master (px) | Runtime (px) | Runtime anchor (px) | RGBA bytes |
|---|---|---|---:|---:|---:|---:|
| R2 | Street House | 0.2 | 672 × 544 | 336 × 272 | (24.6, 198.35) | 365,568 |
| R3 | City House | 0.4 | 768 × 592 | 384 × 296 | (23.85, 215.5) | 454,656 |
| R4 | Terrace House | 0.4 | 736 × 560 | 368 × 280 | (23.65, 197.4) | 412,160 |
| R5 | Corner House | 0.3 | 768 × 576 | 384 × 288 | (15.6, 204.95) | 442,368 |
| U2 | Town Residence | 0.2 | 832 × 608 | 416 × 304 | (24.85, 212.2) | 505,856 |

R3 retains 2.18 m centre spacing between side windows on both floors. R4 retains a single lower side window and two upper windows with three equal clear spans of 1.127 m. Checked on the final Blender meshes against the approved v0.4 measurements.

Local Blender 4.5.17 LTS, Cycles CPU, AgX, 64 samples. Render script at `23263ec`, validator at `967a0cb`. Reopened scenes match their approved geometry, face materials, lighting and camera. Each 40 px/m master and 20 px/m runtime PNG uses straight alpha and retains its approved anchor. The five runtime sprites use 2,180,608 decoded RGBA bytes. These decorative houses use test footprints and have no ownership overlays. Map placement, occlusion and game integration remain untested.

Review in `/workspace/Production_02/Velvet_Crown.html` with the original panels and preview scales. Bundle in `/workspace/Velvet_Crown_Production_02.zip`. It includes approved inputs, render sources, output scenes, PNGs, metadata, validation reports and checksums. The review ZIP remains in the workspace. Its approved scenes and artwork are also in Git.

## Production review 01 · Five houses · APPROVED

All 56 building designs are approved. Golden Rose I and Temple retain their prior production approvals. Martin approved all five renders in series 01 on 2026-12-23 and authorized the next five. The archived bundle preserves the original review labels. The approval in the ledger supersedes them.

| ID | Model | Revision | Master (px) | Runtime (px) | Runtime anchor (px) | RGBA bytes |
|---|---|---|---:|---:|---:|---:|
| R1 | Townhouse | 0.2 | 704 × 544 | 352 × 272 | (28.0, 203.0) | 382,976 |
| U1 | Noble Villa | 0.2 | 832 × 608 | 416 × 304 | (18.6, 211.6) | 505,856 |
| M2 | Arcaded House | 0.3 | 800 × 608 | 400 × 304 | (26.9, 220.4) | 486,400 |
| L4 | Add-on House | 0.2 | 688 × 512 | 344 × 256 | (40.85, 180.25) | 352,256 |
| H4 | Warehouse House | 0.3 | 848 × 592 | 424 × 296 | (23.75, 200.15) | 502,016 |

Local Blender 4.5.17 LTS, Cycles CPU, AgX, 64 samples. Render script at `23263ec`, validator at `967a0cb`. Reopened scenes match their approved geometry, face materials, lighting and camera. Each 40 px/m master and 20 px/m runtime PNG uses straight alpha and retains its approved anchor. The five runtime sprites use 2,229,504 decoded RGBA bytes. These decorative houses use test footprints and have no ownership overlays. Map placement, occlusion and game integration remain untested.

Review in `/workspace/Production_01/Velvet_Crown.html` with the original panels and preview scales. Bundle in `/workspace/Velvet_Crown_Production_01.zip`. It includes approved inputs, render sources, output scenes, PNGs, metadata, validation reports and checksums. The review ZIP remains in the workspace. Its approved scenes and artwork are also in Git.

## Broken Silk III · v0.4 · APPROVED_WORKING_DESIGN

[Awning comparison](/workspace/Review_11/Markyza.jpg) · [Registered panel](/workspace/Review_11/Srovnani.jpg) · [All tiers](/workspace/Review_11/Urovne.jpg) · [Interactive review](/workspace/Review_11/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_11.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [brothel_2_tier_03](/workspace/Review_11/brothel_2_tier_03.jpg) | 560 × 408 | `e29c9a5` | Matched the upper side awning to the plum canvas on the approved Broken Silk II. Preserved all geometry and all other materials. Sash count 14 → 14. The front awning retains its wine fabric, as on Tier II. |

The saved Blender 4.5.17 LTS scene passed geometry and material comparison with v0.3. Verified Cycles CPU at 24 samples, both ownership overlays and three runtime preview sizes. Martin approved the revised awning and authorized production in groups of five, starting with R1, U1, M2, L4 and H4. Placement remains separate. The flowering tree and two additional lamps remain deferred.

## Broken Silk and Blue Anchor · v0.3 · REVIEWED

[Three comparisons](/workspace/Review_10/Srovnani.jpg) · [All tiers](/workspace/Review_10/Urovne.jpg) · [Interactive review](/workspace/Review_10/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_10.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [brothel_2_tier_03](/workspace/Review_10/brothel_2_tier_03.jpg) | 560 × 408 | `0760508` | Matched all roof and dormer materials to the approved Tier I and II roofs. Shifted the building 0.20 m within its fixed plot to clear the side lanterns. Sash count 14 → 14. The green upper awning remains distinct from the new roof. |
| [brothel_3_tier_02](/workspace/Review_10/brothel_3_tier_02.jpg) | 536 × 400 | `8a892b5` | Used Harbour wood and stone footings. Reduced all eleven windows, with warm honey glazing and a rectangular upper centre sash measuring 1.12 by 1.23 m in place of the 1.82 by 1.81 m arch. Sash count 11 → 11. The balcony rail partly obscures the sills. |
| [brothel_3_tier_03](/workspace/Review_10/brothel_3_tier_03.jpg) | 576 × 416 | `8a892b5` | Used Harbour timber for walls, dormers and the infill behind the wave emblem. Retained the original window sizes, stone colonnade, teal drapery and cupola. Sash count 13 → 13. The upper centre window remains behind the wave crest. |

The three local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.2 with v0.3 and the registered panel, with 100%, 50% and 25% runtime previews. All three designs fit their registered plots. Each includes separate owned and free overlays. The gallery also includes the approved lower tiers for comparison. Window counts measure separate sash assemblies on all sides, excluding integral fanlights. Map placement and production approval are outstanding. Martin approved all Blue Anchor tiers and requested a purple upper side awning on Broken Silk III. The v0.2 decisions remain on their individual revision records.

## Market · Bank and Shop · v0.4 · APPROVED_WORKING_DESIGN

[Two comparisons](/workspace/Review_09/Srovnani.jpg) · [Interactive review](/workspace/Review_09/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_09.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [bank](/workspace/Review_09/bank.jpg) | 592 × 416 | `c2faec9` | Replaced scales on all four standards with gold coin stacks and enlarged the matching pediment medal. Added brass pulls and a stepped stone lintel between the double doors and the smaller arched window. Sash count 4 → 4. The far front standard is partly behind the column at this angle. |
| [shop](/workspace/Review_09/shop.jpg) | 528 × 360 | `30bb1f1` | Restored a large burgundy purse banner on a braced bracket above the return awning. Retained the front sign, stall inventory, chest and paired gables. Sash count 4 → 4. The new banner overlaps a short section of the striped awning. |

The two local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.3 with v0.4 and the registered panel, with 100%, 50% and 25% runtime previews. Both designs fit their registered plots. Martin requested coin emblems on the Bank banners in place of the scales shown in LOT-A. Window counts measure separate sash assemblies on all sides, excluding integral fanlights. Map placement and production approval are outstanding. Martin approved both working designs. Of 54 building variants in the batch, 51 are approved. Broken Silk III, Blue Anchor II and Blue Anchor III remain on hold along with the flowering tree and two additional lamps. The v0.3 decisions remain on their individual revision records.

## Market, Upper Town, Harbour and Rose Street · v0.3 · REVIEWED

[Five comparisons](/workspace/Review_08/Srovnani.jpg) · [Interactive review](/workspace/Review_08/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_08.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [bank](/workspace/Review_08/bank.jpg) | 616 × 416 | `94ebf18` | Reduced each side to two windows. Added scale standards, a central fanlight, paired lions and a coin medallion. Shifted the bank 0.63 m back inside the lot. Sash count 17 → 4. The central fanlight is separate from the four side windows. |
| [player_house](/workspace/Review_08/player_house.jpg) | 632 × 416 | `e4bdd2b` | Rebuilt the villa with a two-level octagonal turret, a balcony over the entrance and a gold house shield on the arched gate. Split the former full-height glazing by floor. Sash count 12 → 13. The small gate shield replaces the blue flag and still needs owner review. |
| [shop](/workspace/Review_08/shop.jpg) | 528 × 360 | `70caf9b` | Replaced broad glazing with two gable windows, two small side windows, stocked shelves, a brass-bound chest and a hanging purse sign. Sash count 12 → 4. The awnings shade some stock. |
| [slave_market](/workspace/Review_08/slave_market.jpg) | 592 × 400 | `8d7f6ac` | Added four courtyard-facing office windows and two entrance windows. Enclosed the raised platform with closely spaced stakes, a gate opening and a pleated red canopy. Sash count 3 → 6. The banner and column partly screen the front windows. |
| [golden_rose_tier_03](/workspace/Review_08/golden_rose_tier_03.jpg) | 568 × 416 | `45c1c74` | Used the approved Tier II pink palette for the roof and smaller gilded cupola. Added a double arch, two sculpted attendants, rose medallion, flowered gallery and layered cornices. Sash count 13 → 8. The statues and rose petals lose detail at quarter scale. |

The five local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.2 with v0.3 and the registered panel, with 100%, 50% and 25% runtime previews. All five designs fit their registered plots. Golden Rose III includes both ownership overlays and an optional Tier II color comparison in the gallery. Window counts measure separate sash assemblies on all sides, excluding integral fanlights. Map placement and production approval are outstanding. Martin approved Player House, Slave Market and Golden Rose III and requested revisions to Bank and Shop. The v0.2 decisions remain on their individual revision records.

## Harbour and Theatre · v0.3 · APPROVED_WORKING_DESIGN

[Five comparisons](/workspace/Review_07/Srovnani.jpg) · [Interactive review](/workspace/Review_07/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_07.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [H2](/workspace/Review_07/H2.jpg) | 328 × 264 | `2497151` | Ran the exterior stair along the front to a new landing and upstairs door. Set small openings into a warm stone base and timber upper storey. Sash count 9 → 4. The stair partly screens the lower entrance at this angle. |
| [H3](/workspace/Review_07/H3.jpg) | 384 × 288 | `2497151` | Used shutters, a pale masonry facade and a cross-braced balcony with a pitched roof on the right. Sash count 11 → 4. The timber canopy partly screens the balcony door. |
| [H4](/workspace/Review_07/H4.jpg) | 424 × 296 | `2497151` | Reduced three side windows to two and shrank the gable window. Replaced blue boards with timber above the loading doors. Kept the slate roof and jib. Sash count 4 → 3. The crane hook is thin at quarter scale. |
| [H5](/workspace/Review_07/H5.jpg) | 424 × 312 | `c318ca5` | Built three stone arches to carry the upper gallery. Reduced the windows and hung a strip of sailcloth on the side wall. Sash count 13 → 10. The upper gallery shades the arcade below. |
| [studio](/workspace/Review_07/studio.jpg) | 768 × 512 | `bbc9ba6` | Replaced front glazing with two performer standards. Kept two smaller arched windows on each side. Rebuilt the portico, masks, columns and stage curtains. Moved the building back 0.84 m so every mesh fits the original lot. Sash count 17 → 4. At quarter scale the expressions on the masks are difficult to distinguish. |

The five local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.2 with v0.3 and the registered panel, with 100%, 50% and 25% runtime previews. Four decorative houses use test footprints. The Theatre uses its registered studio plot with both ownership overlays. Window counts include dormers and both sides of the Theatre, excluding door fanlights. Map placement and production approval are outstanding. Martin approved all five working designs and authorized Bank, Player House, Shop, Slave Market and Golden Rose III. The v0.2 decisions remain on their individual revision records.

## Market, Lower Town and Harbour · v0.3 · APPROVED_WORKING_DESIGN

[Five comparisons](/workspace/Review_06/Srovnani.jpg) · [Interactive review](/workspace/Review_06/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_06.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [M5](/workspace/Review_06/M5.jpg) | 384 × 288 | `8ff9c2d` | Moved the entrance and turret to a chamfered corner. Used three compact turret panes, two upper side windows and one upper front window. The corner view shows both shop awnings at an angle. |
| [M6](/workspace/Review_06/M6.jpg) | 392 × 288 | `8ff9c2d` | Reduced three upper windows per visible wall to two at 0.69 × 1.01 m. Added a timber gable and tiled side shelter. The hanging fruit partly merges with the roof shadow at quarter scale. |
| [L1](/workspace/Review_06/L1.jpg) | 256 × 200 | `427f253` | Replaced two side windows with one centered 0.71 × 0.97 m shuttered opening. Added narrow entrance lights and a tiled canopy. The entrance canopy screens part of the small facade windows. |
| [L3](/workspace/Review_06/L3.jpg) | 328 × 264 | `427f253` | Reduced the glazing, aligned the single windows on both side floors and shifted the arched entrance left of the bench. The shutter details soften at quarter scale. |
| [H1](/workspace/Review_06/H1.jpg) | 304 × 216 | `427f253` | Restored warm plaster and natural stone. Kept blue slate on the roof and canopy. Added one small side window beside the service door under the net. The fishing net reads as a single rope at quarter scale. |

The five local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.2 with v0.3 and the registered panel, with 100%, 50% and 25% runtime previews. These are decorative houses on test plots. Map placement and production approval are outstanding. Martin approved all five working designs and authorized H2, H3, H4, H5 and Theatre. The v0.2 decisions remain on their individual revision records.

## Upper Town and Market · v0.3 · APPROVED_WORKING_DESIGN

[Five comparisons](/workspace/Review_05/Srovnani.jpg) · [Interactive review](/workspace/Review_05/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_05.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [U4](/workspace/Review_05/U4.jpg) | 424 × 304 | `1c3fde0` | Reduced the upper side row to two windows, shortened the upper glazing and used a pair of quieter honey glass lights on the bay. The bay partially screens the far front window. |
| [U5](/workspace/Review_05/U5.jpg) | 400 × 312 | `1c3fde0` | Raised the upper row by 0.22 m and added keystones, a continuous layered stone cornice and projecting corbels. The corbels read as a continuous band at quarter scale. |
| [M1](/workspace/Review_05/M1.jpg) | 336 × 272 | `1c3fde0` | Reduced the upstairs panes to 0.69 × 1.01 m, reduced the ground floor glazing and replaced the attic light with a shuttered vent. The striped awning partly screens the side windows below. |
| [M3](/workspace/Review_05/M3.jpg) | 336 × 248 | `fc432ef` | Rebuilt the bakery with a lower oven wing, connected chimney, segmented stone arch, coals, layered flames, a separate wood pile and teal bread awning. The fixed camera shows the bread counter on the left wall. Flame detail merges at quarter scale. |
| [M4](/workspace/Review_05/M4.jpg) | 352 × 288 | `1c3fde0` | Used two compact upstairs windows per elevation, reduced their glow and replaced the attic light with a timber vent. Kept the outdoor table and canopy. The canopy still screens part of the ground floor. |

The five local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.2 with v0.3 and the registered panel, with 100%, 50% and 25% runtime previews. These are decorative houses on test plots. Map placement and production approval are outstanding. Martin approved all five working designs and authorized M5, M6, L1, L3 and H1. The v0.2 decisions remain on their individual revision records.

## Side windows · v0.4 · APPROVED_WORKING_DESIGN

[Gallery](/workspace/Review_04/Velvet_Crown.html) · [Comparison](/workspace/Review_04/Srovnani.jpg) · [Editable package](/workspace/Velvet_Crown_04.zip)

- [R3](/workspace/Review_04/R3.jpg) · Moved each side window 0.45 m toward the wall centre on both floors. Centre spacing changed from 3.08 m to 2.18 m. Sizes are unchanged.
- [R4](/workspace/Review_04/R4.jpg) · Preserved the lower side opening and added a second upper side window. Three equal clear spans of 1.12667 m separate the outside frame edges and the wall ends.

Local source `b8b0f65`. Reopened the two Blender scenes and measured the side windows on the saved meshes. The plot, camera, scale and anchors match v0.3. Inspected full and reduced previews. No placement tests or game integration. M2 and R5 v0.3 are approved working designs and remain byte-identical. Martin approved both v0.4 designs and requested the next five corrections.

## Review round 1 · v0.3 · REVIEWED

Martin approved M2 and R5 at v0.3. His gallery export requests closer side windows for R3 and an evenly spaced upper pair for R4 with the ground floor untouched. Only those two revisions are authorized.

[Four comparisons](/workspace/Review_03/Srovnani.jpg) · [Interactive review](/workspace/Review_03/Velvet_Crown.html) · [Source and masters](/workspace/Velvet_Crown_03.zip)

| Model | Runtime px | Local source | Changes and review points |
|---|---|---|---|
| [M2](/workspace/Review_03/M2.jpg) | 400 × 304 | `2223b57` | Reduced the upper side row from four to two openings and the side arcade glazing from three to two. Narrowed the three front lights and added timber braces. Some arcade columns overlap the entrance in the game camera. |
| [R3](/workspace/Review_03/R3.jpg) | 384 × 296 | `2223b57` | Reduced side openings to two per floor and bay lights from four to two. Shortened upper windows, added lintels and trained a vine up the rear corner. The balcony rails and flower boxes merge at quarter scale. |
| [R4](/workspace/Review_03/R4.jpg) | 368 × 280 | `51ed8d8` | Rebuilt the recessed gable and wraparound loggia with a single upper front arch, stone rails, seating, lanterns and wisteria. The fixed game camera exposes more roof and less of the dining furniture than the panel. |
| [R5](/workspace/Review_03/R5.jpg) | 384 × 288 | `51ed8d8` | Kept two compact bay lights upstairs and two smaller side windows. Added a round crest and a separate side dormer, and reduced the ground floor side row. The bay hides part of the far window surround in this view. |

The four local Blender 4.5.17 LTS scenes were reopened and checked at 24 samples in Cycles CPU with AgX. The gallery compares v0.2 with v0.3 and the registered panel, with 100%, 50% and 25% runtime previews. These are decorative houses on test plots. Map placement and production approval are outstanding. All 24 other corrections and both additional lamp objects remain deferred. The v0.2 decisions remain on their individual revision records.

[Gallery](/workspace/Review/Velvet_Crown.html) · [Contact sheet](/workspace/Review/Contact.jpg) · [Ownership overlays](/workspace/Review/Auras.jpg) · [Ledger](OVERNIGHT_BATCH_STATUS.json)

Review images are in the private Cloud workspace and the owner package. Use the packaged report for portable links.

## Original gallery instructions · v0.2

Open the self-contained HTML in a browser. Select a model, compare the registered
panel with the two renders, then inspect the three runtime scales. The gallery
uses compressed previews. The complete package contains the full RGBA PNGs and
the original extracted panel bytes. Click a preview for a larger view.

Choose **Schvaluji v0.2** to accept the second working design, **Preferuji v0.1**
to prefer the first or **Chci úpravu** to request a change. Leave unresolved
items blank. Add a note as needed. Export via **Stáhnout rozhodnutí** and return
the JSON, or send individual IDs and verdicts. The page makes no network writes
and no changes to the approval register. Local browser storage depends on the
browser and file location. Export the decisions before moving the HTML file.

Please review the new blue flag and gold house symbol on **player_house**
separately. Also check the angular guardian sculptures, regular window lighting,
the visibility of the workshop tools and how well the establishment levels
separate at quarter scale. The full set uses a fixed isometric camera. The
reference panels include different viewing angles and artwork detail.

## Scope and technical review

All attempted assets below have both v0.1 and v0.2. None are blocked. The
already approved Golden Rose I and Temple were excluded. The other decoration
sets remain reference inventory. All new images are working renders. There are
no new production approvals, engine changes, map edits or live exports.

- Verified the restored 99,680,674-byte reference ZIP, 31 sheet digests and 57 panel identities and checksums. The registered panels remain outside public Git.
- Reopened all 114 .blend files in Blender 4.5.17 LTS. Verified Cycles CPU, AgX, 8 and 16 samples, camera 60°/0°/45°, sun 40°/0°/−35°, plot meshes where assigned, 40 px/m master, 20 px/m runtime, RGBA transparency, opaque bounds, anchors and checksums. All runtime images fit 2048². The houses fit 512².
- Inspected both revisions and the v0.2 scale previews. Fine props and heraldry can merge at 25%. Check placement, depth, occlusion, empty rival plots and wall seams in a separate map test before integration. Decorative models use test archetypes without fixed placement.
- Inspected 42 Standard-color overlay passes at 24 samples, two per eligible v0.2 model. Overlay and sprite use the same orthographic camera, anchor and dimensions. Corrected the original last-pass color metadata in staging by reopening the saved scenes.
- Decoded RGBA for all new v0.2 interactive variants is 30.85 MB plus 46.09 MB for both sets of overlays. Loading all 76.94 MB at once would exceed the approximate 60 MB lot budget before adding the two approved assets. Measure the active tier and state set before integration. Houses use 11.09 MB and props 0.82 MB separately. Figures exclude mipmaps and engine overhead.
- Local candidate files are under /workspace/staging/{id}/{v01,v02}/. The archive uses the same relative structure. Blender files use editable part meshes. Objects within a part can contain disconnected islands. The saved .blend uses a relative render path. Work on a copy or select a fresh output before rendering.
- Each revision has validation.json, scene_audit.json, metadata, a log, master PNG, .blend and three runtime images. Exact source commits, CI IDs, artifact expirations and digests are recorded in the ledger. source/ contains the batch scripts and version snapshots. The standalone component study is under bench/ in the complete package.

## Attempted and completed v0.2 candidates in production order

Each title opens the corresponding comparison sheet. Sizes are runtime pixels.

### 01 · [Townhouse](/workspace/Review/comparisons/R1.jpg)

`R1` · Rose Street · HOUSE-R / R1 / Townhouse · 352 × 272 px · QA passed · **v0.2 design approved**

- **v0.1** Thin isolated vine, empty bench corner and large bright panes.
- **v0.2** Cascading roses, side pots, divided panes, quoins and entry steps.
- **Review** The dormer reads as a dark cap. Roses simplify to dots at quarter scale.

### 02 · [Noble Villa](/workspace/Review/comparisons/U1.jpg)

`U1` · Upper Town · HOUSE-U / U1 / Noble Villa · 416 × 304 px · QA passed · **v0.2 design approved**

- **v0.1** Blank wall above the portal and an abrupt end to the garden.
- **v0.2** Added an arched flower window, corner stonework and a return hedge.
- **Review** The clipped hedge and narrow cypress look stiff.

### 03 · [Arcaded House](/workspace/Review/comparisons/M2.jpg)

`M2` · Market · HOUSE-M / M2 / Arcaded House · 400 × 304 px · QA passed · **v0.2 revision requested** Separate adjacent windows.

- **v0.1** The deep arcade hides the entrance and its side wall is blank.
- **v0.2** Lit the door, glazed the return and added a paved plinth, bracing and stock.
- **Review** The columns still hide part of the central door. Fine arches fade at quarter scale.

### 04 · [Add-on House](/workspace/Review/comparisons/L4.jpg)

`L4` · Lower Town · HOUSE-L / L4 / Add-on House · 344 × 256 px · QA passed · **v0.2 design approved**

- **v0.1** Bare gable, shadowed entry and unsupported lean-to edge.
- **v0.2** Added upright posts, patching, side windows, a barrel and two lanterns.
- **Review** The door is still recessed and the patched roof looks orderly.

### 05 · [Warehouse House](/workspace/Review/comparisons/H4.jpg)

`H4` · Harbour · HOUSE-H / H4 / Warehouse House · 432 × 296 px · QA passed · **v0.2 revision requested** Reduce window size and excessive blue, restoring natural masonry colors wherever the reference uses stone.

- **v0.1** The crane ends in a thread. Bare timber dominates the door and side.
- **v0.2** Added a curved hook, blue boards, cargo, service door and a striped shelter.
- **Review** The thin hook fades at quarter scale. The broad slate roof dominates.

### 06 · [Street House](/workspace/Review/comparisons/R2.jpg)

`R2` · Rose Street · HOUSE-R / R2 / Street House · 336 × 272 px · QA passed · **v0.2 design approved**

- **v0.1** The striped canopy dominates a bare side facade.
- **v0.2** Wraparound rose course, bench, upper piers and a planter.
- **Review** The canopy still shadows the door. The floral strip merges when small.

### 07 · [City House](/workspace/Review/comparisons/R3.jpg)

`R3` · Rose Street · HOUSE-R / R3 / City House · 384 × 296 px · QA passed · **v0.2 revision requested** Reduce the window count and shrink upper glazing.

- **v0.1** Tall unsupported bay and a blank wall below it.
- **v0.2** Added a deep rose bed, mouldings, side furnishings and flowers along the bay.
- **Review** Dark balcony rails obscure the bottom edge of one window.

### 08 · [Terrace House](/workspace/Review/comparisons/R4.jpg)

`R4` · Rose Street · HOUSE-R / R4 / Terrace House · 384 × 288 px · QA passed · **v0.2 revision requested** Match the terrace reference and reduce the window count.

- **v0.1** Arcade is sterile and the terrace furniture disappears.
- **v0.2** Wisteria, benches, extra lanterns and a gable cornice.
- **Review** Wisteria reads as a single stripe and the terrace is tight.

### 09 · [Corner House](/workspace/Review/comparisons/R5.jpg)

`R5` · Rose Street · HOUSE-R / R5 / Corner House · 392 × 288 px · QA passed · **v0.2 revision requested** Reduce the window count and shrink upper glazing.

- **v0.1** Roof and bay look too similar to R3.
- **v0.2** Added a projecting pediment and a second trail of flowers at the corner.
- **Review** The two dormers compete with the bay crown.

### 10 · [Town Residence](/workspace/Review/comparisons/U2.jpg)

`U2` · Upper Town · HOUSE-U / U2 / Town Residence · 416 × 304 px · QA passed · **v0.2 design approved**

- **v0.1** Balcony and pediment seem detached, garden missing.
- **v0.2** Linked them with slender columns and added a hedge, piers and cypresses.
- **Review** Window spacing is regular and the balustrade fades at a distance.

### 11 · [Garden House](/workspace/Review/comparisons/U3.jpg)

`U3` · Upper Town · HOUSE-U / U3 / Garden House · 392 × 312 px · QA passed · **v0.2 design approved**

- **v0.1** The tiny isolated fountain lacks a garden setting.
- **v0.2** Water jets, curved hedge, hanging wisteria and a long garden border.
- **Review** The basin occupies much of the approach. Check clearance in the map.

### 12 · [City Mansion](/workspace/Review/comparisons/U4.jpg)

`U4` · Upper Town · HOUSE-U / U4 / City Mansion · 424 × 304 px · QA passed · **v0.2 revision requested** Reduce the scale and prominence of upper windows.

- **v0.1** Unsupported turret and exposed side wall make this read like R5.
- **v0.2** Paired supports below the bay, white flowers, corner blocks and evergreens.
- **Review** The dormer sits directly behind the turret from this camera.

### 13 · [Grand Estate](/workspace/Review/comparisons/U5.jpg)

`U5` · Upper Town · HOUSE-U / U5 / Grand Estate · 400 × 312 px · QA passed · **v0.2 revision requested** Articulate the empty band between windows and roof.

- **v0.1** Entrance stairs lack the stone guardian pair.
- **v0.2** Sculpted paired lions on tall plinths, new lanterns and a planted return.
- **Review** The lion forms need finer carving. They read as plinths at small sizes.

### 14 · [Small Shop](/workspace/Review/comparisons/M1.jpg)

`M1` · Market · HOUSE-M / M1 / Small Shop · 336 × 272 px · QA passed · **v0.2 revision requested** Reduce window size.

- **v0.1** Plain square shop front, sparse below the awning.
- **v0.2** Added a produce rack, barrel, gable timbers and another lamp.
- **Review** Bright glazing competes with the red canopy.

### 15 · [Bakery](/workspace/Review/comparisons/M3.jpg)

`M3` · Market · HOUSE-M / M3 / Bakery · 352 × 264 px · QA passed · **v0.2 revision requested** Match the bakery reference, rebuild the oven firebox and contrast the side canopy fabric against the wall.

- **v0.1** Shallow oven reads like a lamp, no attic detail.
- **v0.2** Added stacked fuel, second flue and flowered loft window.
- **Review** Bread is repetitive and firewood partly hides the oven glow.

### 16 · [Tavern House](/workspace/Review/comparisons/M4.jpg)

`M4` · Market · HOUSE-M / M4 / Tavern House · 352 × 288 px · QA passed · **v0.2 revision requested** Reduce the size and prominence of windows.

- **v0.1** Single table under a plain parasol, no garden detail.
- **v0.2** Added stools, bench, planters and a climbing vine.
- **Review** The table is small and the parasol is nearly flat.

### 17 · [Corner House](/workspace/Review/comparisons/M5.jpg)

`M5` · Market · HOUSE-M / M5 / Corner House · 392 × 288 px · QA passed · **v0.2 revision requested** Reduce both the number and size of windows.

- **v0.1** Green canopy ends too abruptly at the corner.
- **v0.2** Turned the canopy onto the front with a second awning, planter and gold trim.
- **Review** The bay cap is angular. Green cloth carries most of the identity.

### 18 · [Covered Stall House](/workspace/Review/comparisons/M6.jpg)

`M6` · Market · HOUSE-M / M6 / Covered Stall House · 384 × 288 px · QA passed · **v0.2 revision requested** Reduce upper window size.

- **v0.1** Dark narrow stall, no hanging produce.
- **v0.2** Added a side display, canopy, light and suspended clusters.
- **Review** The merchandise is dark beneath the projection.

### 19 · [Worker’s House](/workspace/Review/comparisons/L1.jpg)

`L1` · Lower Town · HOUSE-L / L1 / Worker’s House · 248 × 200 px · QA passed · **v0.2 revision requested** Replace the two oversized side windows with one smaller opening.

- **v0.1** Thin overhang and clean foundation look too new.
- **v0.2** Added canopy posts, rough base courses and sparse ivy.
- **Review** The front door has low contrast under its awning.

### 20 · [Tenement House](/workspace/Review/comparisons/L2.jpg)

`L2` · Lower Town · HOUSE-L / L2 / Tenement House · 360 × 272 px · QA passed · **v0.2 design approved**

- **v0.1** Upper storey needs bracing. Entry wall feels empty.
- **v0.2** Timber uprights, balcony posts, lower sash and a lamp.
- **Review** Laundry flattens against the front rail.

### 21 · [Old Townhouse](/workspace/Review/comparisons/L3.jpg)

`L3` · Lower Town · HOUSE-L / L3 / Old Townhouse · 328 × 264 px · QA passed · **v0.2 revision requested** Reduce window size.

- **v0.1** Too little stone, empty foot of the facade.
- **v0.2** Exposed corner stones, low masonry, a bench and a short vine.
- **Review** Regular stonework makes the house look recently repaired.

### 22 · [Town Block](/workspace/Review/comparisons/L5.jpg)

`L5` · Lower Town · HOUSE-L / L5 / Town Block · 408 × 304 px · QA passed · **v0.2 design approved**

- **v0.1** Large bare side elevation weakens the crowded tenement read.
- **v0.2** Added side balcony, hanging wash, extra glazing and porch supports.
- **Review** The upper extension intersects the lower roof and needs cleaner flashing.

### 23 · [Fisherman’s House](/workspace/Review/comparisons/H1.jpg)

`H1` · Harbour · HOUSE-H / H1 / Fisherman’s House · 288 × 224 px · QA passed · **v0.2 revision requested** Reduce window size and excessive blue, restoring natural masonry colors wherever the reference uses stone.

- **v0.1** Blue roof gives little evidence of a fishing house.
- **v0.2** Added a hanging net, life ring and weathered stone footing.
- **Review** The thin net loses contrast at half scale.

### 24 · [Dockhouse](/workspace/Review/comparisons/H2.jpg)

`H2` · Harbour · HOUSE-H / H2 / Dockhouse · 368 × 280 px · QA passed · **v0.2 revision requested** Reduce window size and excessive blue, restoring natural masonry colors wherever the reference uses stone.

- **v0.1** Floating stair rail and weak landing connection.
- **v0.2** Added stair balusters, landing, upper cladding and lighting.
- **Review** The steep stair rail needs a cleaner upper joint.

### 25 · [Seaside House](/workspace/Review/comparisons/H3.jpg)

`H3` · Harbour · HOUSE-H / H3 / Seaside House · 392 × 296 px · QA passed · **v0.2 revision requested** Reduce window size and excessive blue, restoring natural masonry colors wherever the reference uses stone.

- **v0.1** Blank roof above an unadorned straight balcony.
- **v0.2** Added a large projecting dormer, cross bracing and lower stone courses.
- **Review** The dormer cap has little surface detail.

### 26 · [Pier Building](/workspace/Review/comparisons/H5.jpg)

`H5` · Harbour · HOUSE-H / H5 / Pier Building · 416 × 312 px · QA passed · **v0.2 revision requested** Reduce window size and excessive blue, restoring natural masonry colors wherever the reference uses stone.

- **v0.1** The pier arcade has no deck. Little maritime detail.
- **v0.2** Added a timber apron, rope net, buoy and braces.
- **Review** Some rope detail merges into the canopy and the arcade is dark.

### 27 · [Town Hall](/workspace/Review/comparisons/town_hall.jpg)

`town_hall` · Upper Town · LOT-A / r1c3 · 688 × 480 px · QA passed · **v0.2 design approved**

- **v0.1** Plain drum, identical side openings and a weak civic skyline.
- **v0.2** Added flags, side heraldry, drum ribs and paired stair piers.
- **Review** The dome is prominent, but the gold emblem is hard to parse from afar.

### 28 · [Clinic](/workspace/Review/comparisons/clinic.jpg)

`clinic` · Rose Street · LOT-A / r1c4 · 728 × 512 px · QA passed · **v0.2 design approved**

- **v0.1** The featureless red roof and stark white gable overpower the medical symbol.
- **v0.2** Added vines, dormers, flues, a smaller cross and planting.
- **Review** The crosses lose contrast against the roof at quarter scale.

### 29 · [Theatre](/workspace/Review/comparisons/studio.jpg)

`studio` · Upper Town · LOT-A / r2c1 · 768 × 520 px · QA passed · **v0.2 revision requested** Reduce window count and match the Theatre reference more closely.

- **v0.1** Bare roofline, long plain flank and weak stage lighting.
- **v0.2** Added rooftop figures, flags, lantern posts and a banner on the return.
- **Review** The rooftop figures are schematic. Masks resemble a paired gold dot at quarter scale.

### 30 · [Bank](/workspace/Review/comparisons/bank.jpg)

`bank` · Market · LOT-A / r2c2 · 592 × 408 px · QA passed · **v0.2 revision requested** Reduce window count.

- **v0.1** Regular windows make the bank look residential. Coin badges repeat.
- **v0.2** Added security bars, side scales, finials and stone pilasters.
- **Review** The guardian lions lack facial definition and the coin motif is small.

### 31 · [Arena](/workspace/Review/comparisons/arena.jpg)

`arena` · Lower Town · LOT-A / r2c3 · 912 × 608 px · QA passed · **v0.2 design approved**

- **v0.1** The open ring has no spectator seating. Its upper storey looks fragile.
- **v0.2** Added stepped seating, heavier upper masonry, banners, awnings and fire bowls.
- **Review** The ring reads clearly. Banners overlap near the entry and the top colonnade is thin.

### 32 · [School](/workspace/Review/comparisons/school.jpg)

`school` · Upper Town · LOT-D / r1c1 · 744 × 528 px · QA passed · **v0.2 design approved**

- **v0.1** One thin arcade and a dark dome give weak identification.
- **v0.2** Added an upper loggia, flowering canopy, stair sculptures and additional banners.
- **Review** The flowering arcade is distinct but the small figures and crest are hard to read.

### 33 · [Player House](/workspace/Review/comparisons/player_house.jpg)

`player_house` · Upper Town · LOT-B / r1c2 · 632 × 408 px · QA passed · **v0.2 revision requested** Rework to match the registered residence reference.

- **v0.1** Empty gate, dark door and small house marker.
- **v0.2** Added ironwork with a gold house, blue flag, lighting, sash and shrubs.
- **Review** The new house emblem and flag require explicit design review. The balcony shadows the door.

### 34 · [Shop](/workspace/Review/comparisons/shop.jpg)

`shop` · Market · LOT-B / r1c3 · 560 × 384 px · QA passed · **v0.2 revision requested** Reduce window count.

- **v0.1** The cloth obscures the front badge and upper wall is empty.
- **v0.2** Added an outward-facing bag banner, flowered windows, dormer, goods and lighting.
- **Review** The front bag is partly hidden. The side standard is clearer.

### 35 · [Workshop](/workspace/Review/comparisons/workshop.jpg)

`workshop` · Lower Town · LOT-B / r1c4 · 568 × 408 px · QA passed · **v0.2 design approved**

- **v0.1** The bright blob in the forge and domestic side elevation obscure its craft function.
- **v0.2** Added a rack of blades, coloured cloth rolls, lean-to, flame tips and a flue.
- **Review** The forge still dominates. Individual swords disappear at small sizes.

### 36 · [Prison](/workspace/Review/comparisons/prison.jpg)

`prison` · Lower Town · LOT-C / r2c2 · 728 × 496 px · QA passed · **v0.2 design approved**

- **v0.1** Open-looking upper windows and a bare roof weaken the fortified silhouette.
- **v0.2** Added grilles, return crenellations, a roof house and two fire bowls.
- **Review** Bar spacing is fine and the conical watch roofs look plain.

### 37 · [City Gate](/workspace/Review/comparisons/city_gate.jpg)

`city_gate` · Lower Town · LOT-B / r2c2 · 632 × 472 px · QA passed · **v0.2 design approved**

- **v0.1** The opening faces across the road and towers do not meet the southern walls.
- **v0.2** Rotated the superstructure, aligned it to the wall axis and filled both ends to the plot boundaries.
- **Review** The road is now visible. Wall seams and depth sorting require a map test.

### 38 · [Farm](/workspace/Review/comparisons/farm.jpg)

`farm` · Outside the walls · LOT-B / r2c3 · 736 × 520 px · QA passed · **v0.2 design approved**

- **v0.1** Silo and barn stand on a largely empty pad, with no mill.
- **v0.2** Added a windmill, wheat rows, fences and silo hoops.
- **Review** The windmill partly overlaps the silo. The yard is paved and there are no livestock.

### 39 · [Casino](/workspace/Review/comparisons/centre.jpg)

`centre` · Market · LOT-D / r1c3 · 800 × 560 px · QA passed · **v0.2 design approved**

- **v0.1** The rectangular casino has weak gaming cues and a bare side facade.
- **v0.2** Added dice, spade banner, flank arcades, curtains and paired cupolas.
- **Review** The footprint is squarer than the curved reference. The dice read only at larger scales.

### 40 · [Slave Market](/workspace/Review/comparisons/slave_market.jpg)

`slave_market` · Harbour · LOT-C / r1c4 · 608 × 408 px · QA passed · **v0.2 revision requested** Add missing windows and rework the palisade and remaining structure to match LOT-C r1c4.

- **v0.1** The office hides the platform and much of the fenced yard.
- **v0.2** Rotated the ensemble on its plot, added a lectern, entry posts and platform lanterns.
- **Review** The yard is visible but the office side facing it is bare.

### 41 · [The Golden Rose / Flourishing](/workspace/Review/comparisons/golden_rose_tier_02.jpg)

`golden_rose_tier_02` · Rose Street · EST-GR / middle · 528 × 392 px · QA passed · **v0.2 design approved**

- **v0.1** Too few roses and the side balcony floats.
- **v0.2** Draped both rails with flowers and added loggia arches, a dormer and supports.
- **Review** The long side rail still looks delicate. The rose insignia shrinks to a dot at quarter scale.

### 42 · [The Golden Rose / The Golden Rose](/workspace/Review/comparisons/golden_rose_tier_03.jpg)

`golden_rose_tier_03` · Rose Street · EST-GR / right · 592 × 440 px · QA passed · **v0.2 revision requested** Use the Tier II pink roof palette and increase architectural opulence.

- **v0.1** The dome is clear but the entrance lacks sculpture and planting.
- **v0.2** Paired seated carvings, flower beds, rose standard and finials.
- **Review** The carvings are abstract. The central cupola dominates the roof.

### 43 · [The Broken Silk / Dive](/workspace/Review/comparisons/brothel_2_tier_01.jpg)

`brothel_2_tier_01` · Lower Town · EST-LT / left · 504 × 376 px · QA passed · **v0.2 design approved**

- **v0.1** The roof is neat, the yard empty and the loft blank.
- **v0.2** Added salvaged patch boards, shutters, uneven fence and spare barrel.
- **Review** Weathering is blocky and the upper floor is very dark.

### 44 · [The Broken Silk / Established](/workspace/Review/comparisons/brothel_2_tier_02.jpg)

`brothel_2_tier_02` · Lower Town · EST-LT / middle · 528 × 392 px · QA passed · **v0.2 design approved**

- **v0.1** The bare balcony and plain wood upper storey need an inhabited feel.
- **v0.2** Projecting cloth, lanterns, corner vine and balcony supports.
- **Review** The canopy reads more purple than the red standard. Shaded entry needs contrast.

### 45 · [The Broken Silk / Notorious](/workspace/Review/comparisons/brothel_2_tier_03.jpg)

`brothel_2_tier_03` · Lower Town · EST-LT / right · 552 × 408 px · QA passed · **v0.2 revision requested** Match roof color to Broken Silk I and II.

- **v0.1** Green roof distinguishes it but the front feels as plain as tier two.
- **v0.2** Large central dormer, projecting portal and a line of lanterns.
- **Review** The upper lanterns and projecting pediment crowd the central window.

### 46 · [The Blue Anchor / Dockside Dive](/workspace/Review/comparisons/brothel_3_tier_01.jpg)

`brothel_3_tier_01` · Harbour · EST-HB / left · 512 × 384 px · QA passed · **v0.2 design approved**

- **v0.1** No rigging, sparse deck and too clean a canopy.
- **v0.2** Added rope rails, patching, cargo and the centre window.
- **Review** Cargo is visible but the roof patches are regular. Check quay height before placement.

### 47 · [The Blue Anchor / Established](/workspace/Review/comparisons/brothel_3_tier_02.jpg)

`brothel_3_tier_02` · Harbour · EST-HB / middle · 536 × 400 px · QA passed · **v0.2 revision requested** Reduce blue wall saturation and window size to match the panel.

- **v0.1** Plain dock edge and sparse upper rail.
- **v0.2** Added support posts, a red and ivory life ring, cargo and rope rails.
- **Review** The buoy becomes a speck at quarter scale. Rope rails need more sag.

### 48 · [The Blue Anchor / Renowned](/workspace/Review/comparisons/brothel_3_tier_03.jpg)

`brothel_3_tier_03` · Harbour · EST-HB / right · 576 × 416 px · QA passed · **v0.2 revision requested** Reduce blue wall saturation to match the panel.

- **v0.1** The wave arch protrudes above a flat roof slope.
- **v0.2** Raised a blue cupola behind the arch, stronger columns and additional lamps.
- **Review** The circular crest and small dome overlap. Check the deck edge against the quay.

### 49 · [The Gilded Veil / Backroom House](/workspace/Review/comparisons/brothel_4_tier_01.jpg)

`brothel_4_tier_01` · Market · EST-MK / left · 496 × 368 px · QA passed · **v0.2 design approved**

- **v0.1** Blank plaster above the canopy. Scales are visible from one side only.
- **v0.2** Added a shuttered sash, exposed bracing, stone base, cargo and second standard.
- **Review** The scales are thin at quarter scale. The attic wall feels empty.

### 50 · [The Gilded Veil / Established](/workspace/Review/comparisons/brothel_4_tier_02.jpg)

`brothel_4_tier_02` · Market · EST-MK / middle · 520 × 384 px · QA passed · **v0.2 design approved**

- **v0.1** The bare loggia needs more emphasis.
- **v0.2** Added arches, white flowering vines and a gabled dormer.
- **Review** The flowers read as a white line and shallow arches are obscured.

### 51 · [The Gilded Veil / Premier House](/workspace/Review/comparisons/brothel_4_tier_03.jpg)

`brothel_4_tier_03` · Market · EST-MK / right · 528 × 400 px · QA passed · **v0.2 design approved**

- **v0.1** Green accents are sparse and front columns too thin.
- **v0.2** Added side scales, stone entrance arch, finials and white flowers.
- **Review** The projecting arch intersects the front rail visually. The roof needs more gilding.

### 52 · [The Violet Salon / Modest Salon](/workspace/Review/comparisons/brothel_5_tier_01.jpg)

`brothel_5_tier_01` · Upper Town · EST-UT / left · 520 × 384 px · QA passed · **v0.2 design approved**

- **v0.1** Empty upper front, no garden and flat sides.
- **v0.2** Added a rounded sash, purple flower beds, side light and cypresses.
- **Review** The low garden is small and the dormer pair may feel too ornate for tier one.

### 53 · [The Violet Salon / Established Salon](/workspace/Review/comparisons/brothel_5_tier_02.jpg)

`brothel_5_tier_02` · Upper Town · EST-UT / middle · 544 × 400 px · QA passed · **v0.2 design approved**

- **v0.1** The balcony reads as a plain horizontal line.
- **v0.2** Flowered rails, arch detail, garden planting and supporting columns.
- **Review** The third dormer crowds the roofline. The arch treatment is subtle.

### 54 · [The Violet Salon / Noble Salon](/workspace/Review/comparisons/brothel_5_tier_03.jpg)

`brothel_5_tier_03` · Upper Town · EST-UT / right · 560 × 408 px · QA passed · **v0.2 design approved**

- **v0.1** The purple stair does too much of the work of distinguishing this tier.
- **v0.2** Added twin purple standards, gold finials and a third standard on the return.
- **Review** The extra side standard may compete with the central fleur-de-lis.

### 55 · [Fountain](/workspace/Review/comparisons/fountain.jpg)

`fountain` · Market · DEC-A1 / A1 / Grand Fountain · 336 × 248 px · QA passed · **v0.2 design approved**

- **v0.1** Water is dull and the lower basin wall is bare.
- **v0.2** Added nine curved cascades on two levels, rim bands, relief panels and a finial.
- **Review** Its regular streams need more natural edges. The outer pots break the basin circle.

### 56 · [Flowering tree](/workspace/Review/comparisons/flowering_tree.jpg)

`flowering_tree` · Rose Street focus · DEC-E1 / E2 / Flowering Trees · 360 × 264 px · QA passed · **v0.2 revision requested** Replace oversized spherical masses with fine leaf and blossom clusters.

- **v0.1** Conical canopy looks like a tight clump of balls.
- **v0.2** Extended the lateral boughs, scattered smaller blossoms, exposed roots and petals.
- **Review** The canopy is wider but clusters still read as spheres. Fallen petals need a ground test.

### 57 · [Street lamp](/workspace/Review/comparisons/street_lamp.jpg)

`street_lamp` · Town · DEC-A2 / A2-1 / Street Lamps · 168 × 152 px · QA passed · **v0.2 design approved**

- **v0.1** Plain diagonals and plain foot give a utilitarian silhouette.
- **v0.2** Added brass scrolls between arms, tapered fluting and gold caps.
- **Review** The gold scrolls merge at quarter scale. Only the central three-light variant is modeled.
