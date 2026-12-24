"""Audit the approved-to-production contract, then export half-size game assets."""

import json, hashlib, subprocess
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parent
lod = root / "lod50"
lod.mkdir(exist_ok=True)
report = {}
for key in "A2-1a A2-1b A2-1c A2-2a A2-2b A2-3a A2-3b A2-3c A2-4 A2-5a A2-5b".split():
    master = root / "full" / (key + ".png")
    design = root.parent / "v01" / "full" / master.name
    runtime = lod / master.name
    meta = json.loads(master.with_suffix(".json").read_text())
    assert meta == json.loads(design.with_suffix(".json").read_text())
    assert meta["px_per_m"] == 40
    subprocess.run(
        [
            "magick",
            str(master),
            "-filter",
            "Lanczos",
            "-resize",
            "50%",
            "-depth",
            "8",
            "PNG32:" + str(runtime),
        ],
        check=True,
    )
    stats = {}
    for path, scale in [(master, 1), (runtime, 2)]:
        with Image.open(path) as im:
            assert im.mode == "RGBA" and im.size == (
                meta["width"] // scale,
                meta["height"] // scale,
            )
            assert max(im.size) <= 1024 // scale
            a = np.asarray(im)[:, :, 3].astype(int)
            assert a.min() == 0 and a.max() == 255
            edge = int(max(a[0].max(), a[-1].max(), a[:, 0].max(), a[:, -1].max()))
            assert edge < 12, (key, edge)
            stats[path.parent.name] = {
                "size": im.size,
                "edge_max_alpha": edge,
                "rgba_bytes": im.width * im.height * 4,
                "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
            }
            if scale == 1:
                b = np.asarray(Image.open(design))[:, :, 3].astype(int)
                iou = (
                    np.logical_and(a >= 128, b >= 128).sum()
                    / np.logical_or(a >= 128, b >= 128).sum()
                )
                assert iou > 0.95, (key, iou)
                stats["silhouette_iou"] = round(float(iou), 5)
    meta.update(
        width=meta["width"] // 2,
        height=meta["height"] // 2,
        anchor_px=[x / 2 for x in meta["anchor_px"]],
        px_per_m=20,
    )
    runtime.with_suffix(".json").write_text(json.dumps(meta, indent=2) + "\n")
    report[key] = stats
(root / "validation.json").write_text(json.dumps(report, indent=2) + "\n")
