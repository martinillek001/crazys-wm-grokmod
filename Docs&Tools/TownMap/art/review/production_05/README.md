# Production 05 · Overnight review

**34 of 34 renders ready for review.** Design approval is recorded in the [ledger](../../OVERNIGHT_BATCH_STATUS.json). All renders here await Martin’s decision. The [approved collection](../../assets) stays separate.

Use Blender 4.5.17 LTS and save changes to a new location. Cycles CPU at 64 samples, AgX, transparent canvas, 40 px/m master and 20 px/m runtime. Each PNG uses its matching JSON anchor. For eligible properties, draw the same-size image from aura_owned or aura_free on top at the same origin. The 24-sample layers are reused from the matching approved scenes. The camera, layout data, dimensions and anchors are unchanged. Placement, simultaneous memory use and occlusion in the game remain untested.

Run `sha256sum -c SHA256SUMS.txt` in this directory.

| ID | Name | Design | Files | Validation |
|---|---|---|---|---|
| L3 | Old Townhouse | v03 | [Scene](full/L3.blend) · [Master](full/L3.png) · [Runtime](lod50/L3.png) | [Checks](reports/L3.json) |
| L5 | Town Block | v02 | [Scene](full/L5.blend) · [Master](full/L5.png) · [Runtime](lod50/L5.png) | [Checks](reports/L5.json) |
| H1 | Fisherman’s House | v03 | [Scene](full/H1.blend) · [Master](full/H1.png) · [Runtime](lod50/H1.png) | [Checks](reports/H1.json) |
| H2 | Dockhouse | v03 | [Scene](full/H2.blend) · [Master](full/H2.png) · [Runtime](lod50/H2.png) | [Checks](reports/H2.json) |
| H3 | Seaside House | v03 | [Scene](full/H3.blend) · [Master](full/H3.png) · [Runtime](lod50/H3.png) | [Checks](reports/H3.json) |
| H5 | Pier Building | v03 | [Scene](full/H5.blend) · [Master](full/H5.png) · [Runtime](lod50/H5.png) | [Checks](reports/H5.json) |
| town_hall | Town Hall | v02 | [Scene](full/town_hall.blend) · [Master](full/town_hall.png) · [Runtime](lod50/town_hall.png) | [Checks](reports/town_hall.json) |
| clinic | Clinic | v02 | [Scene](full/clinic.blend) · [Master](full/clinic.png) · [Runtime](lod50/clinic.png) | [Checks](reports/clinic.json) |
| studio | Theatre | v03 | [Scene](full/studio.blend) · [Master](full/studio.png) · [Runtime](lod50/studio.png) | [Checks](reports/studio.json) |
| bank | Bank | v04 | [Scene](full/bank.blend) · [Master](full/bank.png) · [Runtime](lod50/bank.png) | [Checks](reports/bank.json) |
| arena | Arena | v02 | [Scene](full/arena.blend) · [Master](full/arena.png) · [Runtime](lod50/arena.png) | [Checks](reports/arena.json) |
| school | School | v02 | [Scene](full/school.blend) · [Master](full/school.png) · [Runtime](lod50/school.png) | [Checks](reports/school.json) |
| player_house | Player House | v03 | [Scene](full/player_house.blend) · [Master](full/player_house.png) · [Runtime](lod50/player_house.png) | [Checks](reports/player_house.json) |
| shop | Shop | v04 | [Scene](full/shop.blend) · [Master](full/shop.png) · [Runtime](lod50/shop.png) | [Checks](reports/shop.json) |
| workshop | Workshop | v02 | [Scene](full/workshop.blend) · [Master](full/workshop.png) · [Runtime](lod50/workshop.png) | [Checks](reports/workshop.json) |
| prison | Prison | v02 | [Scene](full/prison.blend) · [Master](full/prison.png) · [Runtime](lod50/prison.png) | [Checks](reports/prison.json) |
| city_gate | City Gate | v02 | [Scene](full/city_gate.blend) · [Master](full/city_gate.png) · [Runtime](lod50/city_gate.png) | [Checks](reports/city_gate.json) |
| farm | Farm | v02 | [Scene](full/farm.blend) · [Master](full/farm.png) · [Runtime](lod50/farm.png) | [Checks](reports/farm.json) |
| centre | Casino | v02 | [Scene](full/centre.blend) · [Master](full/centre.png) · [Runtime](lod50/centre.png) | [Checks](reports/centre.json) |
| slave_market | Slave Market | v03 | [Scene](full/slave_market.blend) · [Master](full/slave_market.png) · [Runtime](lod50/slave_market.png) | [Checks](reports/slave_market.json) |
| golden_rose_tier_02 | The Golden Rose / Flourishing | v02 | [Scene](full/golden_rose_tier_02.blend) · [Master](full/golden_rose_tier_02.png) · [Runtime](lod50/golden_rose_tier_02.png) | [Checks](reports/golden_rose_tier_02.json) |
| golden_rose_tier_03 | The Golden Rose / The Golden Rose | v03 | [Scene](full/golden_rose_tier_03.blend) · [Master](full/golden_rose_tier_03.png) · [Runtime](lod50/golden_rose_tier_03.png) | [Checks](reports/golden_rose_tier_03.json) |
| brothel_2_tier_01 | The Broken Silk / Dive | v02 | [Scene](full/brothel_2_tier_01.blend) · [Master](full/brothel_2_tier_01.png) · [Runtime](lod50/brothel_2_tier_01.png) | [Checks](reports/brothel_2_tier_01.json) |
| brothel_2_tier_02 | The Broken Silk / Established | v02 | [Scene](full/brothel_2_tier_02.blend) · [Master](full/brothel_2_tier_02.png) · [Runtime](lod50/brothel_2_tier_02.png) | [Checks](reports/brothel_2_tier_02.json) |
| brothel_2_tier_03 | The Broken Silk / Notorious | v04 | [Scene](full/brothel_2_tier_03.blend) · [Master](full/brothel_2_tier_03.png) · [Runtime](lod50/brothel_2_tier_03.png) | [Checks](reports/brothel_2_tier_03.json) |
| brothel_3_tier_01 | The Blue Anchor / Dockside Dive | v02 | [Scene](full/brothel_3_tier_01.blend) · [Master](full/brothel_3_tier_01.png) · [Runtime](lod50/brothel_3_tier_01.png) | [Checks](reports/brothel_3_tier_01.json) |
| brothel_3_tier_02 | The Blue Anchor / Established | v03 | [Scene](full/brothel_3_tier_02.blend) · [Master](full/brothel_3_tier_02.png) · [Runtime](lod50/brothel_3_tier_02.png) | [Checks](reports/brothel_3_tier_02.json) |
| brothel_3_tier_03 | The Blue Anchor / Renowned | v03 | [Scene](full/brothel_3_tier_03.blend) · [Master](full/brothel_3_tier_03.png) · [Runtime](lod50/brothel_3_tier_03.png) | [Checks](reports/brothel_3_tier_03.json) |
| brothel_4_tier_01 | The Gilded Veil / Backroom House | v02 | [Scene](full/brothel_4_tier_01.blend) · [Master](full/brothel_4_tier_01.png) · [Runtime](lod50/brothel_4_tier_01.png) | [Checks](reports/brothel_4_tier_01.json) |
| brothel_4_tier_02 | The Gilded Veil / Established | v02 | [Scene](full/brothel_4_tier_02.blend) · [Master](full/brothel_4_tier_02.png) · [Runtime](lod50/brothel_4_tier_02.png) | [Checks](reports/brothel_4_tier_02.json) |
| brothel_4_tier_03 | The Gilded Veil / Premier House | v02 | [Scene](full/brothel_4_tier_03.blend) · [Master](full/brothel_4_tier_03.png) · [Runtime](lod50/brothel_4_tier_03.png) | [Checks](reports/brothel_4_tier_03.json) |
| brothel_5_tier_01 | The Violet Salon / Modest Salon | v02 | [Scene](full/brothel_5_tier_01.blend) · [Master](full/brothel_5_tier_01.png) · [Runtime](lod50/brothel_5_tier_01.png) | [Checks](reports/brothel_5_tier_01.json) |
| brothel_5_tier_02 | The Violet Salon / Established Salon | v02 | [Scene](full/brothel_5_tier_02.blend) · [Master](full/brothel_5_tier_02.png) · [Runtime](lod50/brothel_5_tier_02.png) | [Checks](reports/brothel_5_tier_02.json) |
| brothel_5_tier_03 | The Violet Salon / Noble Salon | v02 | [Scene](full/brothel_5_tier_03.blend) · [Master](full/brothel_5_tier_03.png) · [Runtime](lod50/brothel_5_tier_03.png) | [Checks](reports/brothel_5_tier_03.json) |
