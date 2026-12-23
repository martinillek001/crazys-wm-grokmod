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
