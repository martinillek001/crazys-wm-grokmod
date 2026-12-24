# Velvet Crown — Technical Workflow v1.3

## 1. Authority and operating boundaries

This document governs execution, recovery and handoff. [PROJECT_INSTRUCTIONS.md](PROJECT_INSTRUCTIONS.md) is the short bootstrap policy, [ART_BIBLE.md](ART_BIBLE.md) governs art, technical constraints and approval gates, and [REFERENCE_REGISTER.md](REFERENCE_REGISTER.md) identifies exact approved source panels. Latest explicit owner decisions prevail over stale status notes. Current code is authoritative for layout and runtime behavior; concept maps are mood studies only. If a genuine conflict cannot be reconciled, stop at the affected decision, not the entire project.

Repository: `martinillek001/crazys-wm-grokmod`. All art work stays on `art/town-redesign`. Never alter master, merge, integrate live resources, change layout/game logic, force-push, or delete approved data without separate authorization. Working candidates may be committed to the art branch and labeled as such. Only explicitly approved outputs are recorded as final. Use a fresh branch head and compare expected SHA before writing; if changed, re-read and reconcile rather than overwriting another thread. Verify resulting branch head and changed paths. Keep documentation/commits in English, conversation in Czech.

## 2. Resume checklist (every new thread or continuation)

1. Discover the GitHub and Files capabilities available in this session; use existing authorization, request connection only if actually missing.
2. Get current art branch HEAD and inspect the latest Art Bible, register, workflow, asset notes, commits and relevant Actions runs. Look for in-flight work before creating a duplicate render. The last user-approved phase and the next pending gate define the scope. Reconcile any newer explicit owner approval against the durable asset record; if evidence is available, commit the corrected status before proceeding. Do not treat assistant-suggested wording, silence or technical success as owner approval.
3. Recover required references using section 3; verify identity. Recover latest build outputs using section 6.
4. Proceed with the next authorized phase, taking technical decisions independently. Do not restart the environment or ask for previously recorded approvals.
5. Present the actual deliverable at the applicable gate, with verified status and any blocker.

## 3. Reference recovery — do not stop at the first missing file

- Exact original sheet ID, archive-relative path, panel position and SHA-256 come from REFERENCE_REGISTER.md. Verify SHA-256 on original bytes before cropping. Display the exact selected panel; a crop has a separate checksum. Do not use a regenerated image, a different panel or a composition overview in place of it.
- First inspect relevant mounted conversation files. Use Files to search Project/conversation and Library when necessary; for a known Library folder, list `/Velvet Crown`. Materialize the exact returned file ID as raw bytes into the working environment when needed. A Library path is not a sandbox path.
- Verified persistent Library location: `/Velvet Crown/Velvet_Crown_Town_Art_v1.zip` (99,680,674 bytes), with 31 original sheets and manifests; `/Velvet Crown/VC_REF_Temple_LOT-A.png` (287,706 bytes) is a convenience crop. Folder: https://chatgpt.com/library/d/libdir_fde3_d-6b2b00de1a248191bd33e46daea8dcb0_71eed7b2d6d881918387f80cd7579acc . Search by name/path first because backing IDs may change.
- ZIP originals are NOT in GitHub as of this document. The register is not a substitute for image bytes. If Library recovery fails, inspect accessible Project files, available conversation attachments and verified repo/release/artifact locations. Use legitimate connected tools; do not guess a private URL or fabricate files. For GitHub releases the connector fetch supports the repository releases endpoint, but binary release upload is not assumed available.
- Temple = `references/LOT-A.png`, top row column 2, original SHA-256 `21f26d697c7ade69ee3e54a367d07525bb7ec88bb5db213d470efd74704f00d9`. Explicit reference selection is already approved. Verify, crop and show it; do not reopen selection absent a mismatch or requested change.
- Ask Martin for the smallest missing item only after exhausting reasonable authorized routes. Report precisely which attempts failed. Do not require manual file uploads when you can retrieve the file.

## 4. Approval gates and autonomous execution

The owner approves the reference, geometry, material/render test and final production deliverable/technical validation according to Art Bible. Previous explicit approvals remain valid. A reference display is a verification step, not a new selection vote. If an approval is ambiguous, mark VERIFY; do not promote a candidate. Once a phase is authorized, carry out its technical substeps without intermediate approval: source inspection, implementation, fixes, job triggering, polling, download, inspection, staging and validation. Stop at the agreed actual deliverable, not at individual tools, routine technical decisions or an unsuccessful first attempt. If owner rejects, iterate the same model/phase; do not silently change design or move to the next asset. Do not assume blanket approval for batch production.

For each phase:
- Record asset ID, exact reference and constraints. Use current code for coordinates, plot, kind, anchor and aura applicability.
- Implement using the existing shared library, modular geometry and accepted style. Keep candidate versions and source history.
- Run a genuine Blender render or applicable test, recover the output and inspect it. Do not substitute generated concept art for a render.
- Fix routine issues autonomously. For materially different design choices, present alternatives to Martin.
- Present actual PNG(s), relevant comparison and technical facts. Clearly distinguish source-ready, running, render-success, validated, owner-approved, archived and integrated.
- Record approval and provenance only when supported by explicit owner statements. Mark uncertainty honestly. On receiving an explicit approval, update the asset record and any conflicting Art Bible/handoff status in the same active task, before moving to the next asset or ending the handoff; include the decision, timestamp/date, exact approved revision/run and pending separate gates. Verify the commit. If unable to write, report the exact unsaved approval and blocker rather than implying the record is current.

## 5. Blender and CI

Reuse existing scripts under `../blender/`: lib.py, buildings.py, town_map.py, aura.py, compose_map.py and `../make_town_map.py`. Never export to live Resources during art staging. Use existing pilot/production workflows under .github/workflows. Baseline: portable official Blender 4.5.17 LTS on ubuntu-24.04, SHA-256 verification, Actions cache, Cycles CPU, headless. Check current workflow rather than reinstalling. The user's RTX 4070 is a possible later local OptiX option; do not assume remote access to it.

Render baseline: ortho camera 60/0/45, sun 40/0/-35, 40 px/m master, 20 px/m runtime/background, 8–32 test samples, 64 production, 24 aura samples where relevant. Match Art Bible constraints. Use same camera/canvas/anchor for auras and sprite; holdout geometry for overlays. Preserve single Golden Rose entry and prominent rose flag. For Freestyle in an empty scene, a lineset can exist with no linestyle: initialize `ls.linestyle = bpy.data.linestyles.new(...)` when None. Reuse tested v0.2 implementation rather than repeating the failure.

Use push triggers or an available authorized dispatch/rerun tool. A commit must be verified to have triggered the matching workflow; don't assume it ran. If dispatch unavailable, inspect path filters and use a legitimate relevant commit when appropriate. Do not manufacture unrelated commits or require the owner to press buttons you can avoid.

## 6. Monitor, recover, inspect and validate

During active execution check the exact run for the expected head SHA; examine job steps and logs. Approximate polling intervals, adjusted to actual queue/render duration: <=1 min 15–20 s, 1–3 min 20–30 s, 3–10 min 30–60 s, longer 1–2 min. Avoid tight loops and keep owner informed of material progress. After a failure read the log, isolate cause, apply scoped fix, rerun and verify. If repeated attempts cannot solve it, report actual error and alternatives tried. Do not claim ongoing background monitoring after response completion without active scheduling capability.

After success:
1. List artifacts for that exact run; select by expected name/revision, check expiration, download ZIP via connector.
2. Access actual mounted bytes (or materialize if needed), verify ZIP members/integrity and extract safely. Use container verification before linking files. Inspect real PNG at full size and runtime scale; compare with exact reference/previous version. Do not claim visual inspection from log data alone.
3. Validate image mode/alpha, size, anchor, projection, absence of clipping, relevant aura alignment, memory budget and runtime previews (100%, 50%, 25%). Test placement and depth/occlusion in actual map separately; a flat preview is not an in-game test. For a service/non-ownable asset, generate auras only if required by actual game behavior.
4. Present real PNG inline if available, downloadable bundle, verified run link, source commit, key metrics and remaining limitations. Successful CI is not artistic approval.
5. If outputs cannot be downloaded, try the other legitimate supported recovery route; provide verified link and clearly distinguish missing visual verification. If turn must end with an external run active, report precise status/run link and next recovery action; resume by inspecting that run, not starting another.

## 7. Archive and handoff

Scripts, workflows, Art Bible and approvals live in the art branch. On 2026-12-23 Martin explicitly requested the approved Blender files and supporting assets in Git. The [portable collection](assets/README.md) includes the approved masters, including both larger pilot scenes, in ordinary Git. Keep original reference archives and duplicate ZIPs separate. Store final bundles and originals in approved durable storage such as personal Library or owner-managed release/backups; verify by listing and, when needed, materializing. Actions artifacts are temporary and can expire; record expiration. Do not claim a release upload or Project attachment if only a Library copy exists.

For each asset record: ID, source sheet/panel/hash, version, phase status, owner approval/date/evidence, branch/commit/run, full/runtime dimensions and anchor, relevant auras, output hashes, durable path or temporary artifact plus expiration, known defects and next gate. If durable upload is unavailable, state that explicitly and give a reproducible source/run path. Never mark archive complete merely because upload was attempted.

## 8. Current handoff baseline (verify live on resume)

- Golden Rose Tier I production sprite and both ownership auras APPROVED by Martin on 2026-12-22 (22:56:55 UTC). Source `6ffe0c9`, run 51189178495; production `01f5cf4`, run 51191028919, artifact 17603956088: success verified, 992x752 full / 496x376 runtime, anchor (196.1,219.45) runtime. Archived and listed in Library at `/Velvet Crown/golden-rose-tier-01-production.zip`; ZIP integrity and all 12 recorded member checksums verified. See [asset approval record](pilots/GOLDEN_ROSE_TIER_01.md). Artistic production gate closed. Artifact expires 2027-01-21; placement/occlusion and game integration remain separate pending tasks.
- Temple v0.2 production APPROVED and archived (2026-12-23). Run 51201579747, artifact 17607033875, Library `/Velvet Crown/temple-production-v02.zip`; see [Temple asset record](pilots/TEMPLE.md). Placement/occlusion and integration remain separate.
- Martin approved all Blue Anchor tiers in review 10 and Broken Silk III v0.4 in review 11. The [ledger](OVERNIGHT_BATCH_STATUS.json) records 54 approved building designs and two approved props beyond the two production pilots. Martin approved production series 01 (R1, U1, M2, L4 and H4) on 2026-12-23. Martin approved series 02 (R2, R3, R4, R5 and U2) on 2026-12-23. [Series 03](review/production_03) covers U3, U4, U5, M1 and M3 and was approved on 2026-12-23. Martin approved [series 04](review/production_04) and requested overnight production on 2026-12-23. Martin approved all 34 renders in [series 05](review/production_05) on 2026-12-24. All five series are stored in the workspace as verified ZIPs. Git also contains the approved scenes, sprites, overlays, metadata and checksums in the assets directory. Defer the flowering tree and both extra lamps.
- This is a historical handoff snapshot, not a substitute for current status. Update per-asset records after each meaningful result.

## 9. Definition of done for the current phase

A phase is done only when the authorized deliverable is actually produced, checked, shown, documented and approved where required. Technical obstacles are the assistant's responsibility within the approved scope. The owner is not a CI operator. Report genuine blockers only after reasonable recovery attempts, never fabricate success, and never bypass an artistic or integration gate.
