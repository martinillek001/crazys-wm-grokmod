"""Read-only tile and boundary checks. Write the report and offline review page."""

import base64
import hashlib
import json
import sys
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parent
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
tiles = root / "runtime"
meta = json.loads((root / "map_bg.json").read_text())
assert (meta["width"], meta["height"], meta["px_per_m"]) == (8000, 4240, 20)
assert meta["camera"]["rot_deg"] == [60, 0, 45]
assert meta["sun_rot_deg"] == [40, 0, -35]
assert meta["anchor_px"] == [3681.8, 1940.7]
master = root / "map_bg.png"
reference = Image.open(master)
assert reference.size == (8000, 4240) and reference.mode == "RGB"
report = {"sha256": hashlib.sha256(master.read_bytes()).hexdigest(), "levels": {}}
data = {}
for level, width, height, size in (
    ("z1", 8000, 4240, 1024),
    ("z05", 4000, 2120, 1024),
    ("z025", 2000, 1060, 2048),
):
    level_data = np.empty((height, width, 3), dtype=np.uint8)
    count = 0
    for y in range(0, height, size):
        for x in range(0, width, size):
            name = (
                "bg_z025"
                if level == "z025"
                else f"bg_{level}_r{y // size}_c{x // size}"
            )
            f = tiles / (name + ".jpg")
            with Image.open(f) as im:
                assert im.size == (min(size, width - x), min(size, height - y))
                assert im.format == "JPEG" and im.mode == "RGB"
                level_data[y : y + size, x : x + size] = np.asarray(im)
            data[name] = base64.b64encode(f.read_bytes()).decode()
            count += 1
    stats = {"width": width, "height": height, "textures": count}
    if level == "z1":
        ref = np.asarray(reference)

        def delta(a, b):
            return np.abs(a.astype(np.int16) - b.astype(np.int16))

        def boundary_errors(a, b, step):
            out = []
            for j in range(step, len(a), step):
                decoded = a[j].astype(np.int16) - a[j - 1]
                raw = b[j].astype(np.int16) - b[j - 1]
                out.append(round(float(delta(decoded, raw).mean()), 3))
            return out

        stats["jpeg_boundary_mae_y"] = boundary_errors(level_data, ref, size)
        stats["jpeg_boundary_mae_x"] = boundary_errors(
            level_data.swapaxes(0, 1), ref.swapaxes(0, 1), size
        )
        stats["mean_abs_error"] = round(
            sum(
                float(delta(level_data[j : j + 100], ref[j : j + 100]).sum())
                for j in range(0, height, 100)
            )
            / ref.size,
            3,
        )
        stats["render_band_contrast_ratio"] = []
        for j in range(424, 4240, 424):
            values = [
                float(delta(ref[k], ref[k - 1]).mean()) for k in range(j - 6, j + 7)
            ]
            stats["render_band_contrast_ratio"].append(
                round(values[6] / np.median(values), 3)
            )
        assert max(stats["render_band_contrast_ratio"]) < 1.25, stats
        assert max(stats["jpeg_boundary_mae_x"] + stats["jpeg_boundary_mae_y"]) < 13, (
            stats
        )
        assert stats["mean_abs_error"] < 8, stats
    report["levels"][level] = stats
assert len(data) == 53 == len(list(tiles.glob("*.jpg")))
report["runtime_bytes"] = sum(f.stat().st_size for f in tiles.glob("*.jpg"))
(root / "validation.json").write_text(json.dumps(report, indent=2) + "\n")
for name in list(data):
    src = root.parent / 'map01' / 'runtime' / (name + '.jpg')
    data['old_'+name] = base64.b64encode(src.read_bytes()).decode()
page = (
    (root / "review.html")
    .read_text()
    .replace("__TILES__", json.dumps(data))
    .replace("__HASH__", report["sha256"])
)
(output / "Velvet_Crown.html").write_text(page)
print(report)
