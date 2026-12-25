# Velvet Crown — Town Art Bible v1.7

Status: reference review complete; Golden Rose Tier I v0.2 production sprite and both ownership auras approved and archived; Temple v0.2 production approved and archived; all 56 building designs approved, all 56 production renders approved; not a game integration. Base game commit `bb3618d9fd577bfd70f588a31f3fcccd6f3b63a5`. Work on `art/town-redesign` only. No changes to master, src, Resources, game logic, layout, saves or tests. No merge without explicit owner approval.

## Documentation authority
[PROJECT_INSTRUCTIONS.md](PROJECT_INSTRUCTIONS.md) is the project bootstrap; [WORKFLOW.md](WORKFLOW.md) defines autonomous technical execution, recovery, monitoring and archiving; this Art Bible remains authoritative for visual direction, technical art constraints and approval gates; [REFERENCE_REGISTER.md](REFERENCE_REGISTER.md) defines exact approved reference panels. Read all on resume.

## Reference authority
REFERENCE_REGISTER.md identifies 31 original sheets in the local archive Velvet_Crown_Town_Art_v1.zip by stable ID and SHA-256. The archive is stored in personal ChatGPT Library at `/Velvet Crown/Velvet_Crown_Town_Art_v1.zip` (verified present, 99,680,674 bytes), not in GitHub. Temple convenience crop: `/Velvet Crown/VC_REF_Temple_LOT-A.png`. Follow WORKFLOW.md for recovery and checksum verification. Approved sheets are authoritative only for the listed panels; supporting sheets are supplementary. Reference Register v1.4 records explicit selection of all 15 individual interactive lots, 15 establishment variants, 26 decorative house types and seven decoration sets. Only the selected panels are authorized. Before each model, display the exact approved original panel and verify its identity; no repeat reference selection is required unless the panel is unavailable or a change is requested. Never substitute a rejected or regenerated reference. District overview images are mood studies, not accurate geometry. Keep version history and record approvals. A concept is not an approved 3D model.

## Mandatory approval gates
- Archive membership and sheet-level approval do not authorize any individual panel for production. A panel must be identified by sheet ID, original image checksum, exact panel position and asset ID, and explicitly confirmed by Martin before modeling. The explicit approvals recorded in Reference Register v1.4 satisfy the reference-selection gate; reconstructed approvals alone do not.
- Do not use rejected, superseded or unverified panels. Keep them only as archival evidence, never as active references. Slave Market is explicitly approved as LOT-C r1c4 only; LOT-A r2c4, LOT-D r2c2 and LOT-E r1c4 are excluded. Player House uses LOT-B r1c2 with a distinctive flag or heraldic marker whose design still needs approval. Do not select by visual similarity or use a district composition instead.
- Stop at each agreed artistic/production approval gate and present its actual deliverable (verified reference, geometry preview, material/render test, final sprite or technical validation as applicable). Previously recorded explicit reference approvals satisfy reference selection; still display the exact original panel. Within an authorized phase, autonomously execute all technical substeps, including diagnosing and fixing CI, polling, retrieving outputs and validation, without asking for intermediate permission. Wait for explicit approval before crossing an unapproved gate or starting the next asset. If rejected, revise the same phase. No automatic progression beyond gates, bulk production, or implied approval from silence.
- Record asset ID, exact reference panel, revision, approval and deliverable/checksum in the register or an approval log. Only approved deliverables may be committed as completed art; no integration into master or the game without separate explicit approval.
- When approval is ambiguous, mark BLOCKED / VERIFY, not APPROVED.

## Style C: Painterly Anime Renaissance
Readable silhouettes, warm window light, stylized masonry and wood, hand-painted-looking surface variations, restrained outlines, coherent common lighting. Concept sheets 3:1; district and city composition sheets 16:9. Neither ratio defines the game projection.
Functional landmarks must be recognizable. Decorative houses have visible doors, no flags, emblems, shop signs, assigned gameplay functions or click targets. Upper Town houses of all types may have flowers, statues and garden ornaments. Final sprites have no text, owner marks or explicit content.
All 5 establishments have three tiers: Dive, Townhouse, Noble Salon, keeping identity and footprint. Golden Rose rose/burgundy and rose emblem; Lower Town rival red, Harbour rival light blue, Market rival emerald, Upper Town rival purple. Cloth accents identify district architecture, not ownership; use separate auras. Temple has visible door and small flanking statues; prison barred windows and distinct from gate; clinic medical identity; school distinctive; slave market small building beside timber palisade and auction platform.

| District | Look | Decorative house IDs | Density / tree parameter |
|---|---|---|---|
| Rose Street | Rose plaster, burgundy roofs, flowers and lanterns | R1–R5 | .85 / .12 |
| Upper Town | Pale stone, slate, gardens, statues and cypress | U1–U5 | .40 / .40 |
| Market | Ochre and cream plaster, dark timber, terracotta/slate, colorful stalls, very few pink trees | M1–M6 | .90 / .10 |
| Lower Town | Weathered wood, patched plaster, rusty roofs, sparse plants | L1–L5 | .95 / .06 |
| Harbour | Blue-grey, timber and stone, cargo, nets, warehouses | H1–H5 | .90 / .04 |

## Layout contract
Existing `../blender/town_map.py` is authoritative, not generated concept maps. Keep all 20 lot IDs, coordinates, district keys, kinds and footprints. City bounds x=-100..100, y=-100..110; river x=104..158; outer walls only, open eastern quay, bridge, three piers and farm outside southwest of gate. Market square 35 x 50 m with ten stalls and fountain; bank and temple on north edge. No invented internal walls or terraces.

## Technical contract
Reuse current Blender pipeline: lib.py, buildings.py, town_map.py, aura.py, compose_map.py and ../make_town_map.py. Orthographic camera 60/0/45, sun 40/0/-35. Existing Cycles/AgX baseline; compare render style experiments with same projection/light. 40 px/m master sprites, 20 px/m runtime and background. RGBA straight-alpha PNG; 1024 px JPEG background tiles; max 2048 px each game texture; lot sprites/auras ~60 MB decoded; at most ~40 unique decor sprites <=512 px at game scale. Match sprite/aura canvas and anchor, preserve depth sort and occlusion, shadow alpha below 250. Hidden rival plots plausible when empty. Readability at zoom .5 and district identity at minimum zoom. Three tiers per establishment = 15 variants + 15 other lots = 30 interactive model variants; class switching requires separate engine assessment (no engine work now). 26 decorative house types; procedural variations need not be separate runtime textures.

## Production sequence
1. Establish Blender/bpy environment, test GPU OptiX on user's PC if available, retain CPU fallback. Present results for approval.
2. Present the already approved Golden Rose Tier I reference from EST-GR, left panel, verify the technical constraints and agree the pilot scope before modeling.
3. Build pilot Golden Rose Tier I, test materials and rendering, compare exact reference at game scale.
4. Test Temple, R1, U1, M2, L4, H4, fountain (DEC-A1), flowering tree (DEC-E1), street lamp (DEC-A2).
5. Approve visual pipeline, develop modular parts, complete remaining models, decor and map.
6. Export to separate staging directory using existing scripts. Do not run exporter on live resources. Validate anchors, auras, occlusion, budgets, medallions and rebuild.
7. Deliver handoff ZIP, separate PR after approval; do not merge.

## Archive and licensing
Original project brief specifies no Git LFS currently. Martin authorized the [approved asset handoff](assets/README.md) on 2026-12-23, including editable Blender scenes and supporting files in this art branch. The handoff includes both original pilot masters over 5 MB. Keep duplicate ZIPs and the reference archive outside Git. Documentation, filenames and commits in English. Generated concept art is original AI-assisted reference artwork; no third-party imagery used in the archived reference set. Record tool/model and any third-party source/licence before handoff. See the asset approval log for produced and approved assets; licensing and game integration remain separate.

## Pilot approval log
2026-12-22: Martin confirmed EST-GR left panel, requested a single entrance and larger rose banner, then accepted the improvement in v0.2 and authorized production validation. Source commit `6ffe0c9a58d8a39ebe43cf5cc7dc0614e829bea8`, successful run 51189178495. The final sprite and auras were pending review at that stage (superseded by the approval below). Maintain camera, geometry and art settings of v0.2; production samples 64, auras 24. Poll render jobs during active work at sensible intervals based on duration; report failures and fix within the isolated branch. No master changes.

2026-12-22: Golden Rose Tier I production sprite and both ownership auras explicitly approved by Martin in the continuation thread at 22:56:55 UTC: “Golden Rose – Tier I je schválena včetně produkčního renderu a aur… Dalším modelem je Temple.” Temple start authorized at 23:06:44 UTC (“v poradku, zacni”). Production commit `01f5cf42a642bedd99c03302e1b61eb4f7fc7f52`, successful run 51191028919, artifact 17603956088. Asset-level record: [Golden Rose Tier I](pilots/GOLDEN_ROSE_TIER_01.md). Final art approval is CLOSED; no reapproval or rerender needed unless the owner requests a revision or a real defect is found. Game placement/occlusion and integration remain pending and separate. The approved production ZIP is archived in Library at `/Velvet Crown/golden-rose-tier-01-production.zip`. Temple is authorized to enter its next applicable phase using the approved reference LOT-A r1c2; preserve subsequent approval gates.

Temple v0.2 visual render explicitly approved by owner; proceed to production at 64 samples without changing approved geometry or materials. See [Temple asset record](pilots/TEMPLE.md). Final production review was pending at that stage (superseded below).

2026-12-23: Owner explicitly approved the Temple v0.2 production output. Production run 51201579747 succeeded, archive verified and stored in Library at `/Velvet Crown/temple-production-v02.zip`. See [Temple asset record](pilots/TEMPLE.md). Temple production approval CLOSED. The overnight batch supersedes the former R1 handoff. Placement/occlusion and integration remain separate.

2026-12-23 — Martin approved the v0.2 working designs for Rose Street R1,
Upper Town U1, Lower Town L4 and Harbour H4. He requested fewer closely
spaced windows on Market M2. Preserve the approved work. Production sprites
and map integration require separate approval. See [pilot decisions](OVERNIGHT_BATCH_STATUS.md).

2026-12-23 — Martin approved the R2 working design at v0.2. Production delivery and integration remain separate.

2026-12-23 — Current owner decisions supersede earlier reviews. Martin approved these working designs at v0.2, including the three-light street lamp and the Clinic after an initial request for changes.

R1, U1, L4, R2, U2, U3, L2, L5, town_hall, clinic, arena, school, workshop, prison, city_gate, farm, centre, golden_rose_tier_02, brothel_2_tier_01, brothel_2_tier_02, brothel_3_tier_01, brothel_4_tier_01, brothel_4_tier_02, brothel_4_tier_03, brothel_5_tier_01, brothel_5_tier_02, brothel_5_tier_03, fountain, street_lamp.

He reopened H4 as part of H1–H5. Preserve the prior v0.2 files and decision history. Only M2, R3, R4 and R5 are in the first review round. Stop for owner feedback after presenting them. See [ledger](OVERNIGHT_BATCH_STATUS.json) for the other 24 revisions and two additional lamp designs.

2026-12-23 — Martin approved M2 and R5 at v0.3 through the gallery export. The v0.4 scope is restricted to R3 and R4 side windows. Stop after presenting the pair. Working design approvals now total 31. See the [decision ledger](OVERNIGHT_BATCH_STATUS.json).

2026-12-23 — Martin approved R3 and R4 at v0.4. Follow their compact glazing, deliberate spacing between frames and alignment across floors. Use cornices to divide tall blank bands. Preserve each reference silhouette and the details that identify the business. The next review covers U4, U5, M1, M3 and M4.

2026-12-23 — Martin approved U4, U5, M1, M3 and M4 at v0.3. Reuse the compact honey glazing and distinct roof details where supported by the reference. For fishermen's houses keep slate colors on roof tiles and use warm plaster and natural stone for walls.

2026-12-23 — Martin approved M5, M6, L1, L3 and H1 at v0.3. Use H1 as the Harbour precedent for reduced windows, warm masonry and slate. Preserve the differences between timber, natural stone and plaster on each registered panel.

2026-12-23 — Martin approved H2, H3, H4, H5 and Theatre at v0.3. Keep the approved Theatre as the civic precedent for sparse glazing and legible emblems. Use the approved Tier II rose palette for the Golden Rose III roof.

2026-12-23 — Martin approved Player House, Slave Market and Golden Rose III at v0.3 and reconfirmed Golden Rose II. For the Bank, use coins in place of scales on the standards and separate the fanlight from the doors with a stone lintel. Preserve the Shop storefront and restore a large purse standard on its second street elevation. Check both marks at quarter scale.

2026-12-23 — Martin approved Bank and Shop v0.4. Preserve the coin standards and stone lintel on the Bank and both purse signs on the Shop.

2026-12-23 — Martin requested the remaining building variants. Match Broken Silk III roof tiles and dormers to the approved lower tiers. For Blue Anchor II and III use warm dockside timber, with marine blues on cloth and roof details. Reduce Tier II glazing. Preserve the approved models.

2026-12-23 — Martin approved Blue Anchor II and III at v0.3 and reconfirmed Tier I at v0.2. Match the upper side awning of Broken Silk III to the purple fabric on the approved Tier II. Preserve the wine front awning and the tile palette.

Martin approved Broken Silk III v0.4 on 2026-12-23. Render approved scenes in groups of five for separate production review. Keep geometry, materials and framing unchanged.

2026-12-23 — Martin approved production renders R1, U1, M2, L4 and H4. Keep these five and both pilots unchanged. Series 02 covers R2, R3, R4, R5 and U2.

2026-12-23 — Martin approved production renders R2, R3, R4, R5 and U2. Further work is paused at his request.

2026-12-23 — Martin authorized the next five production renders. Use U3 v0.2 and U4, U5, M1 and M3 v0.3. Keep the approved scenes unchanged. Wait for review after series 03.

2026-12-23 — Martin approved series 03 (U3, U4, U5, M1 and M3) at `7166e79` and authorized series 04 (M4, M5, M6, L1 and L2).

2026-12-23 — Martin approved M4, M5, M6, L1 and L2 at `e8c37e2`. He authorized the remaining 34 renders overnight with approval deferred.

2026-12-24 — Martin approved all 34 renders in series 05 at `90ccb6b`. All 56 building renders are approved. Map placement and integration remain separate.

## DEC-F terrain study 02

The owner requested smaller classical motifs and more surface detail after [study 01](terrain/v01). The owner approved [all five revised surface designs](terrain/v02) at 20 px/m. These samples do not prescribe map geometry or seamless transitions.

## Terrain map 01 · approved design

[Terrain only](terrain/map01) stages the approved F1–F5 language across the original frame and includes W1 river water. The candidate uses a single projected world, delivered in three zoom levels. The source layout and all lot records are unchanged. Static objects, walls, vegetation assets and game integration remain separate. The owner approved the map and W1 at `cdd479c`. The [64-sample production render](terrain/production01) and standalone W1 render passed validation and received owner approval at `b4aa6fb`. Run 51597856833 at a682fb2 supplied all ten map strips. The game remains unchanged.

## Vegetation review 01

[DEC-E1 panels E1–E5](vegetation/v01) received owner approval at `82a0be1` for all five designs. E2 replaces the previous flowering tree canopy with individually modeled flowers and fine branches. E3 and E5 are each a composite object. The gallery uses temporary positions only.

### Vegetation production 01

[Run 51627652707](https://github.com/martinillek001/crazys-wm-grokmod/actions/runs/51627652707) rendered the approved E1–E5 designs at 64 fixed Cycles samples. [Full scenes, runtime sprites and validation](vegetation/production01) were approved by the owner. Terrain placements illustrate scale only. No game changes.

### DEC-A1 · Designs approved

[Decorations 01](decorations/v01) reuses the approved fountain v0.2 as A1. The open pavilion A2, water bearer A3, lion A4 and knight A5 from run 51654850979 received owner approval on 2026-12-24. Production status is recorded below.

### DEC-A1 · Production approved

[Production 01](decorations/production01) contains all five approved designs rendered at 64 fixed samples in run 51660907021. Scene and sprite checks passed. The owner approved all five production renders on 2026-12-24. Game placement remains pending.

### DEC-A2 · Street furniture designs approved

[Street furniture 01](furnishings/v01) retains the approved three-light street lamp as A2-1a. Run 51664695217 supplied the two outstanding lamps and eight independent seating, planting, pergola and boundary models. The owner approved these ten designs on 2026-12-24. Production status follows below. Game placement is pending.

### DEC-A2 · Production approved

[Street furniture production 01](furnishings/production01) contains all eleven approved designs rendered at 64 fixed samples in run 51673047416. Scene and sprite checks passed. The owner approved all eleven production renders on 2026-12-24. Game placement remains pending.

### DEC-C · Harbour designs approved

[Harbour 01](harbour/v01) contains five designs from run 51678493620 approved by the owner on 2026-12-24. The pier and berthed vessels follow the original layout dimensions. Crane and cargo positions are illustrative. No live map or production changes. DEC-B remains pending.

### DEC-C · Harbour production approved

[Harbour production 01](harbour/production01) contains five 64-sample renders from run 51681256244. Scene and sprite checks passed. The owner approved all five production renders on 2026-12-24. Live placement remains pending.

### DEC-D · Fortification designs approved

[Fortifications 01](fortifications/v01) contains five 16-sample studies from run 51682457929. D2 is a standalone decorative gate. The approved LOT-B gate remains authoritative. D4 shows the 54 m span as three repeated units with approaches resolved in revision 02. D5 has no assigned placement. The live layout remains unchanged.

### DEC-D · Bridge revision 02

[Crossing study](fortifications/bridge02) supersedes the D4 placement mockup. The flat terrain span has been removed in this scene. The original modular bridge connects to both roads via paved ramps. A passage runs along the west quay. The owner approved all five designs including this revised crossing on 2026-12-25. Production review remains pending.

### DEC-D · Production approved

[Production 01](fortifications/production01) contains D1–D5 and the complete revised D4 crossing at 64 fixed samples from run 51754586847. Scene, sprite, water and approach checks passed. The owner approved all five production renders and the complete crossing on 2026-12-25. Live map unchanged.
