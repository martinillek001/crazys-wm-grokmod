# Overnight production

[Task authorization](OVERNIGHT_AUTHORIZATION.md) · [Ledger](OVERNIGHT_BATCH_STATUS.json)

Recovered all four segments, verified all 31 sheets against the register
and checked the two reference manifests. The archive SHA-256 and individual
panel digests are recorded in the ledger. Recreate with batch/recover.py.
Local staging is /workspace/staging/{id}/{revision}. Preserve both revisions.
Only the explicitly queued IDs run in CI after a queue change.

Golden Rose I and Temple remain untouched. Decorative archetypes use test footprints. No placement or occlusion
tests in the live game have been performed.

The standalone component bench passed in Blender 4.5.17 LTS for both revisions.
The initial straps had weak contrast, flowers formed a thin strip and bright
glazing dominated. Revised straps, brass pull, hanging flowers and mullions
were checked in run 51206252129 on a020ab6, artifact 17608898783.

## Owner decisions on 2026-12-23

Martin restricted the next review to M2, R3, R4 and R5, followed by a mandatory pause. The later Harbour instruction reopened H4. The Clinic approval supersedes the earlier revision request. Keep the approved triple lamp. Two additional objects (a single post lantern and wall lantern) are deferred. All 57 v0.2 designs were reviewed, with 29 approved and 28 revisions requested. The ledger records the PNG and Blender file hashes, historical decisions and all 24 deferred corrections. Original gallery labels are historical.

## Approved asset handoff · 2026-12-23

Martin requested the [portable collection](assets/README.md) in Git. Its [catalog](assets/catalog.json) covers the 56 approved working scenes and 22 production scenes, including Golden Rose I and Temple. Twenty houses have both versions. All 78 scenes open in Blender 4.5.17 LTS without external dependencies. Historical workspace paths below identify the original builds. Series 03 is approved. Game integration remains separate.

## Production review 05 · Awaiting Martin

Martin authorized overnight production of all remaining buildings after approval of series 04. There are 22 approved production renders and [34 awaiting review](review/production_05). No buildings remain unrendered. No changes were made to the game.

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

## Review package

[Review report](OVERNIGHT_REVIEW.md) · [Per-revision records](OVERNIGHT_BATCH_STATUS.json)

All 54 eligible buildings and three prop pilots reached v0.2 with v0.1
retained. The 114 saved scenes were reopened and checked. The original archives preserve the initial review state. The three-light street lamp was selected from
the approved A2-1 panel. No other standalone decorations were attempted.

| Scope | v0.1 | v0.2 |
|---|---|---|
| Five district pilots | Local | Local |
| Remaining district houses | 51209407142 | 51209947754 |
| Town Hall through Bank | 51210306025 | 51210992931 |
| Arena through Slave Market | 51210735210 | 51211652674 |
| Establishments | 51211147325 | 51211882181 |
| Three prop pilots | Local | Local |

All eight candidate CI runs succeeded. Raw artifacts were retrieved and
checked against GitHub digests. Local and CI renders use Blender 4.5.17 LTS.
The CI validation snapshot for models with overlays initially captured the
last pass color transform and object count. The saved files were checked
independently and the staging reports corrected. See batch/README.md.

Cloud delivery includes /workspace/Review/Velvet_Crown.html and
/workspace/Velvet_Crown_Complete.zip. These files are not in public Git.
No new Library upload is assumed. The individual CI expirations are in
the ledger. Preserve the owner ZIP outside this workspace for retention.

The next gate is Martin's individual visual review. Resume with his decisions,
not a new batch or another run of the last CI queue. Check the proposed
residence flag and active texture budget before any production work.
