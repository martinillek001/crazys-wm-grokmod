"""Reproduce the batch reference crops with Pillow 11.3.0. No automatic approvals."""
import csv
import io
import json
from pathlib import Path
import sys
import zipfile

from references import ART, panel, sha, sheets, store

# Hand-checked separators on the 2172 x 724 boards. Keep the labels.
EDGES = {
    "R": [0, 435, 850, 1253, 1705, 2172],
    "U": [0, 431, 836, 1254, 1660, 2172],
    "L": [0, 452, 840, 1248, 1690, 2172],
    "H": [0, 439, 844, 1256, 1709, 2172],
    "M": [0, 365, 720, 1060, 1478, 1808, 2172],
}


def rect(row):
    ref = row["reference"]
    key, label = ref["sheet"], ref["panel"]
    if key.startswith("HOUSE-"):
        edges = EDGES[key[-1]]
        col = int(row["id"][1])-1
        return [edges[col], 119, edges[col+1], 712]
    if key.startswith("LOT-"):
        col = int(label[-1])-1
        edges = [0, 389, 732, 1084, 1448] if key == "LOT-A" else [0, 362, 722, 1074, 1448]
        if key == "LOT-C":
            edges = [0, 379, 689, 1031, 1448]
        if key == "LOT-D":
            edges = [0, 446, 780, 1106, 1448]
        return [edges[col], 94 if label[1]=="1" else 550, edges[col+1], 550 if label[1]=="1" else 1038]
    if key.startswith("EST-"):
        edges = [0, 684, 1398, 2172]
        col = ["left", "middle", "right"].index(label)
        return [edges[col], 83, edges[col+1], 712]
    return {"fountain":[0,104,475,714], "street_lamp":[0,119,442,714],
            "flowering_tree":[425,115,850,714]}[row["id"]]


def main(path, out):
    if out.resolve().is_relative_to(ART.parents[2]):
        raise ValueError("Keep the sheets outside Git")
    out.mkdir(parents=True, exist_ok=True)
    data = json.loads((ART/"OVERNIGHT_BATCH_STATUS.json").read_text())
    prefix = "Velvet_Crown_Town_Art_v1/"
    source = {}
    with zipfile.ZipFile(path) as archive:
        manifest = json.loads(archive.read(prefix+"REFERENCE_MANIFEST.json"))
        csv_rows = list(csv.DictReader(io.StringIO(archive.read(prefix+"REFERENCE_MANIFEST.csv").decode())))
        for key, (member, expected) in sheets().items():
            for rows in (manifest, csv_rows):
                assert any(m["id"] == key and m["sha256"] == expected and m["path"] == member for m in rows)
            raw = archive.read(prefix+member)
            if sha(raw) != expected:
                raise ValueError(key)
            source[key] = raw
    index = {}
    for row in data["assets"]:
        if row["category"] == "set" or row["phase"] == "APPROVED_BASELINE":
            continue
        key = row["reference"]["sheet"]
        box = rect(row)
        crop = panel(source[key], box)
        store(out/(row["id"]+".png"), crop)
        index[row["id"]] = dict(sheet=key, rect=box, panel_sha256=sha(crop),
                                sheet_sha256=sha(source[key]))
    store(out/"index.json", (json.dumps(index, indent=2)+"\n").encode())
    print(len(source), "verified originals,", len(index), "crops for inspection")


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
