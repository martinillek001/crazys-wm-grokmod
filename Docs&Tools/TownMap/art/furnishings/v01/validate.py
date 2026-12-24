from pathlib import Path
from PIL import Image
import json, subprocess

root = Path(__file__).resolve().parent
result = {}
(root / "lod50").mkdir(exist_ok=True)
for p in sorted((root / "full").glob("A*.png")):
    m = json.loads(p.with_suffix(".json").read_text())
    assert (
        m["camera"] == {"type": "ortho", "rot_deg": [60, 0, 45]}
        and m["sun_rot_deg"] == [40, 0, -35]
        and m["px_per_m"] == 40
    )
    q = root / "lod50" / p.name
    subprocess.run(
        [
            "magick",
            str(p),
            "-filter",
            "Lanczos",
            "-resize",
            "50%",
            "-depth",
            "8",
            "PNG32:" + str(q),
        ],
        check=True,
    )
    result[p.stem] = {}
    for path, scale in [(p, 1), (q, 2)]:
        im = Image.open(path)
        w, h = im.size
        assert (
            im.mode == "RGBA"
            and im.size == (m["width"] // scale, m["height"] // scale)
            and max(im.size) <= 1024 // scale
        )
        a = im.getchannel("A")
        assert a.getextrema() == (0, 255)
        edge = max(
            a.crop(b).getextrema()[1]
            for b in [(0, 0, w, 1), (0, 0, 1, h), (w - 1, 0, w, h), (0, h - 1, w, h)]
        )
        anchor = [i / scale for i in m["anchor_px"]]
        print(path.name, w, h, edge)
        assert edge < 12 and 0 < anchor[0] < w and 0 < anchor[1] < h
        result[p.stem][path.parent.name] = dict(
            size=im.size, edge_alpha=edge, anchor_px=anchor
        )
    m.update(width=w, height=h, px_per_m=20, anchor_px=anchor)
    q.with_suffix(".json").write_text(json.dumps(m, indent=2) + "\n")
assert len(result) == 11
(root / "validation.json").write_text(json.dumps(result, indent=2) + "\n")
