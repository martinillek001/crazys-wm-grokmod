# Staged town art tools

Run from the art directory. Use an external staging folder. The original source
for each asset is the sheet and selected panel in the register. A composition
board, chat thumbnail or earlier version cannot satisfy a file checksum.

## Recover a reference

Use Python with Pillow. Supply the original registered PNG, a ZIP containing it,
or the ordered pieces of a byte-split ZIP. Only the requested member is read.
Do not place original sheets in the public repository.

```sh
python batch/test_references.py
python batch/references.py R1 /path/to/Velvet_Crown_Town_Art_v1.zip --out /path/to/staging
```

For parts, replace the input path with the paths to .001 through .004 in order.
Inspect the verified sheet, confirm the registered label and determine the exact
pixel rectangle. Run again with `--rect LEFT TOP RIGHT BOTTOM` (exclusive right
and bottom, top-left origin). Inspect the resulting panel before modeling.
Record the pixel bounds and crop SHA-256 from the sidecar in the ledger. The
script cannot infer semantic identity. Existing different crops are protected.
Do not assume uniform panel widths. Use a fresh directory for a corrected crop.

## Reproduce the component test

Use an empty external folder per run. Standard CI uses the portable verified
Blender package and the same camera and rendering helpers as the approved
pilots. For local CPU work, CPython 3.11 with bpy 4.5.17, numpy 1.26.4 and
Pillow 11.3.0 can run the same script directly. Importing lib resets the scene.
Always use a disposable process.

```sh
blender -b --factory-startup --threads 4 --python-exit-code 1 -P batch/bench.py -- /path/to/empty
python batch/validate.py /path/to/empty
```

The Python module invocation is `python batch/bench.py -- /path/to/empty`.
Only use `--no-denoise` with a diagnostic build lacking OpenImageDenoise.
For v0.1 use bench.py and components.py at 1080bf4 with the same shared lib
and current validator. The component test has no district, lot or ownership.
Its scale previews measure component readability only.

## Recovery notes

GitHub Actions runs 51178820982 and 51188764501 show a missing denoiser and
an unassigned Freestyle LineStyle respectively. Use the pinned runtime and
assign a LineStyle when the factory scene has none. If the CLI download fails
at the temporary storage redirect, the GitHub connector can retrieve the ZIP.
Verify the artifact digest, CRC and validation manifest before review.
