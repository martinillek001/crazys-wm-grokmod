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
