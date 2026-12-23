"""Verify registered sheets from original PNGs, a ZIP, or ordered raw ZIP chunks."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import zipfile

from PIL import Image

ART = Path(__file__).resolve().parents[1]
REGISTER = ART / "REFERENCE_REGISTER.md"
LIMIT = 128 * 1024**2


def sha(data):
    return hashlib.sha256(data).hexdigest()


def sheets():
    result = {}
    for line in REGISTER.read_text(encoding="utf-8").splitlines():
        fields = [f.strip() for f in line.strip("|").split("|")]
        if len(fields) == 5 and re.fullmatch(r"`[a-f0-9]{64}`", fields[4]):
            result[fields[0]] = (fields[2], fields[4].strip("`"))
    if len(result) != 31:
        raise ValueError("Check register format and sheet count before use")
    return result


def read_sheet(parts, member, expected):
    if sum(p.stat().st_size for p in parts) > LIMIT:
        raise ValueError("Input exceeds the staging limit")
    data = b"".join(p.read_bytes() for p in parts)
    if zipfile.is_zipfile(io.BytesIO(data)):
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            entries = [e for e in archive.infolist()
                       if e.filename == member or e.filename.endswith("/"+member)
                       or e.filename == Path(member).name]
            if len(entries) != 1 or entries[0].file_size > LIMIT:
                raise ValueError(f"Expected one bounded member for {member}")
            data = archive.read(entries[0])
    if sha(data) != expected:
        raise ValueError(f"SHA-256 mismatch for {member}: {sha(data)}")
    with Image.open(io.BytesIO(data)) as im:
        if im.format != "PNG":
            raise ValueError("Expected PNG")
        im.verify()
    return data


def panel(data, rect):
    with Image.open(io.BytesIO(data)) as original:
        x0, y0, x1, y1 = rect
        if not (0 <= x0 < x1 <= original.width and 0 <= y0 < y1 <= original.height):
            raise ValueError("Invalid pixel rectangle")
        out = io.BytesIO()
        original.crop(rect).save(out, "PNG")
        return out.getvalue()


def store(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    with path.open("xb") as f:
        f.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("asset", help="Approved reference identity in the batch ledger")
    parser.add_argument("parts", type=Path, nargs="+")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--rect", type=int, nargs=4, metavar=("LEFT", "TOP", "RIGHT", "BOTTOM"))
    args = parser.parse_args()
    ledger = json.loads((ART/"OVERNIGHT_BATCH_STATUS.json").read_text())
    row = next(r for r in ledger["assets"] if r["id"] == args.asset)
    ref = row["reference"]
    name = ref["sheet"]
    member, digest = sheets()[name]
    if digest != ref["sha256"] or member != ref["path"]:
        raise ValueError("Reconcile ledger with current register first")
    if args.out.resolve().is_relative_to(ART.parents[2]):
        raise ValueError("Keep original reference files outside the checkout")
    raw = read_sheet(args.parts, member, digest)
    args.out.mkdir(parents=True, exist_ok=True)
    store(args.out/(name+".png"), raw)
    record = dict(ref, asset=args.asset, size=Image.open(io.BytesIO(raw)).size,
                  state="SHEET_VERIFIED")
    if args.rect:
        if row["category"] == "set":
            raise ValueError("Select an individual registered item before cropping")
        crop = panel(raw, args.rect)
        store(args.out/(args.asset+".panel.png"), crop)
        record.update(rect=args.rect, panel_sha256=sha(crop), state="VISUAL_CHECK_REQUIRED")
        store(args.out/(args.asset+".panel.json"), (json.dumps(record, indent=2)+"\n").encode())
    print(json.dumps(record, indent=2))


if __name__ == "__main__":
    main()
