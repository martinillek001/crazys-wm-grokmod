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

Martin approved the v0.2 working designs of R1 and U1 together, then L4 and
H4 together. The approvals apply to the local 16-sample renders in the original
gallery at 811187b. The per-revision ledger identifies each PNG and blend by
SHA-256. These decisions supersede the pending labels in the original files.

| Model | Approved design | Local source |
|---|---|---|
| R1 · Rose Street Townhouse | v0.2 | cb8c8dd |
| U1 · Upper Town Noble Villa | v0.2 | c95677b |
| L4 · Lower Town Add-on House | v0.2 | c95677b |
| H4 · Harbour Warehouse House | v0.2 | c95677b |

Martin requested a revision of M2 v0.2 because the windows are too close
together. See the ledger for the latest review counts. Production render approval,
map testing and integration remain separate.

Martin also approved R2 (Street House) v0.2 on 2026-12-23, source `df5a1d0`, run 51209947754, artifact 17612061511.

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
