"""Reopen the original and the production scene, then package the runtime PNG.

Run with bpy and Pillow: python validate_house.py -- ID STAGING OUTPUT
"""
import hashlib
import json
import math
from pathlib import Path
import sys

from PIL import Image, ImageChops, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parent))
from render_house import approved, open_scene, sha


def signature(scene):
    result = hashlib.sha256()

    def add(data):
        result.update(repr(data).encode())
        result.update(b"\n")

    for obj in sorted(scene.objects, key=lambda x: x.name):
        add((obj.name, obj.type, obj.hide_render, tuple(map(tuple, obj.matrix_world))))
        if obj.type == "CAMERA":
            add((obj.data.type, obj.data.ortho_scale, obj.data.shift_x, obj.data.shift_y))
        if obj.type == "LIGHT":
            add((obj.data.type, obj.data.energy, tuple(obj.data.color)))
        if obj.type != "MESH":
            continue
        mesh = obj.data
        add([tuple(v.co) for v in mesh.vertices])
        add([(tuple(f.vertices), f.material_index) for f in mesh.polygons])
        for mat in mesh.materials:
            if not mat:
                add(None)
                continue
            add((mat.name, tuple(mat.diffuse_color)))
            if mat.use_nodes:
                for node in sorted(mat.node_tree.nodes, key=lambda n: n.name):
                    add((node.type, node.name))
                    for port in node.inputs:
                        value = getattr(port, "default_value", None)
                        add((port.name, tuple(value) if hasattr(value, "__iter__") else value))
                add(sorted((x.from_node.name, x.from_socket.name, x.to_node.name, x.to_socket.name)
                           for x in mat.node_tree.links))
    return result.hexdigest()


def write(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n")


def validate(asset, staging, destination):
    row, rev, source = approved(asset, staging)
    root = destination / asset
    full = root / "full"
    master = full / (asset + ".png")
    original = open_scene(source / (asset + ".blend"))
    design_digest = signature(original)
    design_samples = original.cycles.samples
    scene = open_scene(master.with_suffix(".blend"))
    assert signature(scene) == design_digest
    assert scene["approved_blend_sha256"] == row[rev]["sha256"][asset + ".blend"]
    assert scene["asset"] == asset and scene["revision"] == rev
    assert scene["panel_sha256"] == row["reference"]["panel_sha256"]
    assert scene.render.engine == "CYCLES" and scene.cycles.device == "CPU"
    assert scene.render.use_freestyle and scene.render.film_transparent
    assert scene.view_settings.view_transform == "AgX"
    assert scene.cycles.samples == 64 and not scene.cycles.use_adaptive_sampling
    assert scene.render.filepath == "//" + asset + ".png"
    metadata = master.with_suffix(".json")
    assert sha(metadata) == row[rev]["sha256"][metadata.name]
    meta = json.loads(metadata.read_text())
    w, h = meta["width"], meta["height"]
    assert (w, h) == (scene.render.resolution_x, scene.render.resolution_y)
    assert scene.render.resolution_percentage == 100
    assert meta["px_per_m"] == 40 and scene.camera.data.type == "ORTHO"
    def degrees(ob):
        return [round(math.degrees(v), 3) for v in ob.rotation_euler]
    assert degrees(scene.camera) == meta["camera"]["rot_deg"] == [60, 0, 45]
    assert degrees(scene.objects["sun"]) == meta["sun_rot_deg"] == [40, 0, -35]
    assert w % 2 == h % 2 == 0 and max(w, h) <= 2048
    assert 0 < meta["anchor_px"][0] < w and 0 < meta["anchor_px"][1] < h
    assert list(meta["anchor_px"]) == row[rev]["full_anchor"]
    with Image.open(master) as raw, Image.open(source / master.name) as old:
        assert raw.format == "PNG" and raw.mode == "RGBA" and raw.size == old.size == (w, h)
        alpha = raw.getchannel("A")
        assert alpha.getextrema() == (0, 255)
        bbox = alpha.point(lambda a: 255 if a >= 250 else 0).getbbox()
        assert bbox and min(bbox[0], bbox[1], w - bbox[2], h - bbox[3]) > 0
        def composite(img):
            bg = Image.new("RGBA", (w, h), "#eee3d5")
            bg.alpha_composite(img)
            return bg.convert("RGB")
        delta = ImageStat.Stat(ImageChops.difference(composite(old), composite(raw))).mean
        assert max(delta) < 3 and sha(master) != sha(source / master.name), delta
        runtime = raw.resize((w // 2, h // 2), Image.Resampling.LANCZOS)
    lod = root / "lod50"
    lod.mkdir(exist_ok=True)
    runtime.save(lod / master.name)
    runtime_meta = dict(meta, width=w // 2, height=h // 2, px_per_m=20,
                        anchor_px=[v / 2 for v in meta["anchor_px"]])
    assert runtime_meta["anchor_px"] == row[rev]["anchor"]
    write(lod / metadata.name, runtime_meta)
    for pct in [100, 50, 25]:
        size = tuple(round(v * pct / 100) for v in runtime.size)
        zoom = root / f"zoom_{pct}.png"
        runtime.resize(size, Image.Resampling.LANCZOS).save(zoom)
        with Image.open(zoom) as im:
            assert im.mode == "RGBA" and im.size == size and im.getchannel("A").getextrema() == (0, 255)
    assert sha(root / "zoom_100.png") == sha(lod / master.name)
    overlays = {}
    if row["layout"] and row["layout"]["kind"] in ("ownable", "brothel"):
        # The approved working overlays are already at production quality.
        # Geometry, camera, plot and canvas were checked above.
        for state in ("aura_owned", "aura_free"):
            file = source / (state + ".png")
            assert sha(file) == row[rev]["sha256"][file.name]
            overlay_dir = root / state
            for scale in ("full", "lod50"):
                (overlay_dir / scale).mkdir(parents=True, exist_ok=True)
            overlay = overlay_dir / "full" / master.name
            overlay.write_bytes(file.read_bytes())
            with Image.open(overlay) as im:
                assert im.mode == "RGBA" and im.size == (w, h)
                l, t, right, bottom = im.getchannel("A").point(lambda x: 255 if x > 4 else 0).getbbox()
                assert min(l, t, w - right, h - bottom) > 0
                half = im.resize(runtime.size, Image.Resampling.LANCZOS)
                half.save(overlay_dir / "lod50" / master.name)
            overlays[state] = dict(source_sha256=sha(file), samples=24,
                                   anchor_px=meta["anchor_px"], runtime_anchor=runtime_meta["anchor_px"])
    files = {str(f.relative_to(root)): sha(f) for f in sorted(root.rglob("*"))
             if f.is_file() and f.name != "production_report.json"}
    report = dict(asset=asset, revision=rev, status=scene["status"],
                  source_commit=row[rev]["source_commit"], approved_blend_sha256=scene["approved_blend_sha256"],
                  reference=row["reference"], test_plot_m=row.get("test_plot_m"), layout=row["layout"],
                  blender="4.5.17 LTS", engine="Cycles CPU", color="AgX", samples=64,
                  design_samples=design_samples, scene_signature=design_digest, scene_match=True,
                  mean_abs_rgb_difference=delta, solid_bbox=bbox, metadata=meta,
                  runtime_size=runtime.size, runtime_anchor=runtime_meta["anchor_px"],
                  decoded_runtime_bytes=runtime.width * runtime.height * 4,
                  ownership_auras=bool(overlays), overlays=overlays, placement_tested=False, sha256=files)
    write(root / "production_report.json", report)
    print("Validated", asset, rev, bbox, delta, runtime.size, runtime_meta["anchor_px"])


if __name__ == "__main__":
    name, src_dir, dest_dir = sys.argv[sys.argv.index("--") + 1:]
    validate(name, Path(src_dir).resolve(), Path(dest_dir).resolve())
