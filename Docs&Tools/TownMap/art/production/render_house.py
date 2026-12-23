"""Render one approved static house using Blender 4.5.17 LTS.

Run with bpy or blender -b -P production/render_house.py -- ID STAGING OUTPUT.
Use the ledger snapshot for the corresponding production round.
"""
import hashlib
import json
from pathlib import Path
import shutil
import sys

import bpy


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def approved(asset, staging):
    ledger = json.loads((Path(__file__).resolve().parents[1] / "OVERNIGHT_BATCH_STATUS.json").read_text())
    batch = ledger["production_round"]
    assert asset in batch["scope"] and batch["samples"] == 64
    row = next(x for x in ledger["assets"] if x["id"] == asset)
    rev = batch["approved_revisions"][asset]
    assert row["owner_approval"] == row[rev]["decision"]["status"] == "APPROVED_WORKING_DESIGN"
    assert row["layout"] is None and row["reference"]["approval"] == "APPROVED"
    source = staging / asset / rev
    for ext in (".blend", ".json", ".png"):
        assert sha(source / (asset + ext)) == row[rev]["sha256"][asset + ext]
    return row, rev, source


def open_scene(path):
    assert bpy.app.version == (4, 5, 17)
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False, use_scripts=False)
    return bpy.context.scene


def render(asset, staging, destination):
    row, rev, source = approved(asset, staging)
    src = source / (asset + ".blend")
    scene = open_scene(src)
    assert scene["asset"] == asset and scene["revision"] == rev
    assert scene["panel_sha256"] == row["reference"]["panel_sha256"]
    assert scene.render.engine == "CYCLES" and scene.cycles.device == "CPU"
    assert scene.render.film_transparent and scene.render.use_freestyle
    assert scene.view_settings.view_transform == "AgX"
    full = destination / asset / "full"
    full.mkdir(parents=True, exist_ok=False)
    scene.cycles.samples = 64
    scene.cycles.use_adaptive_sampling = False
    scene["status"] = "PRODUCTION_CANDIDATE_REVIEW_REQUIRED"
    scene["approved_blend_sha256"] = sha(src)
    scene.render.filepath = "//" + asset + ".png"
    shutil.copyfile(src.with_suffix(".json"), full / (asset + ".json"))
    bpy.ops.wm.save_as_mainfile(filepath=str(full / src.name), relative_remap=False)
    scene.render.filepath = str(full / (asset + ".png"))
    bpy.ops.render.render(write_still=True)
    print("Rendered", asset, rev, bpy.app.version_string, scene.cycles.samples, "samples")


if __name__ == "__main__":
    name, src_dir, dest_dir = sys.argv[sys.argv.index("--") + 1:]
    render(name, Path(src_dir).resolve(), Path(dest_dir).resolve())
