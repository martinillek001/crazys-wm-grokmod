"""Check staged component renders and make transparent zoom previews."""
import hashlib
import json
from pathlib import Path
import sys

from PIL import Image


def validate(root):
    root = Path(root).resolve()
    if root.is_relative_to(Path(__file__).resolve().parents[4] / "Resources"):
        raise ValueError("Staging only")
    m = json.loads((root / "bench.json").read_text())
    report = json.loads((root / "report.json").read_text())
    assert report["status"] == "PENDING_OWNER_REVIEW" and report["objects"] > 0
    assert report["purpose"] == "Component tests only"
    assert report["engine"] == "CYCLES" and report["device"] == "CPU" and report["color"] == "AgX"
    assert report["camera"] == "ORTHO" and m["camera"]["type"] == "ortho"
    assert report["camera_deg"] == m["camera"]["rot_deg"] == [60, 0, 45]
    assert report["sun_deg"] == m["sun_rot_deg"] == [40, 0, -35]
    w, h = m["width"], m["height"]
    assert m["px_per_m"] == 40 and w % 8 == h % 8 == 0 and max(w, h) <= 1024
    x, y = m["anchor_px"]
    cx, cy = m["center_local"]
    assert 0 < x < w and 0 < y < h
    assert abs(x-w/2+cx*40) < .051 and abs(y-h/2-cy*40) < .051
    with (root / "bench.blend").open("rb") as f:
        assert f.read(7) == b"BLENDER" and f.seek(0, 2) > 1024
    with Image.open(root / "bench.png") as im:
        assert im.format == "PNG" and im.mode == "RGBA" and im.size == (w, h)
        a = im.getchannel("A")
        assert a.getextrema() == (0, 255)
        bbox = a.point(lambda v: 255 if v >= 250 else 0).getbbox()
        assert bbox and min(bbox[0], bbox[1], w-bbox[2], h-bbox[3]) > 0
        runtime = im.resize((w//2, h//2), Image.Resampling.LANCZOS)
    for zoom in (100, 50, 25):
        size = (w*zoom//200, h*zoom//200)
        dest = root / f"zoom_{zoom}.png"
        runtime.resize(size, Image.Resampling.LANCZOS).save(dest)
        with Image.open(dest) as check:
            assert check.size == size and check.mode == "RGBA" and check.getbbox()
    files = ("bench.blend", "bench.png", "bench.json", "report.json",
             "zoom_100.png", "zoom_50.png", "zoom_25.png")
    result = dict(report, solid_bbox=bbox, runtime_size=runtime.size, runtime_anchor=[x/2, y/2],
                  decoded_runtime_bytes=w*h, sha256={
                      f: hashlib.sha256((root/f).read_bytes()).hexdigest() for f in files})
    (root/"validation.json").write_text(json.dumps(result, indent=2)+"\n")
    return result


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Validation requires assertions")
    print("VC_BENCH_CHECK", json.dumps(validate(sys.argv[1])))
