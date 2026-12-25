"""Check actual geometry in the saved crossing, independent of generator functions."""

from pathlib import Path
import bpy, json, hashlib

here = Path(__file__).resolve().parent / "bridge"
layout = json.loads((here / "layout.json").read_text())
bpy.ops.wm.open_mainfile(
    filepath=str(here / "D4.blend"), load_ui=False, use_scripts=False
)
s = bpy.context.scene
assert (
    s.cycles.samples == 64 and not s.cycles.use_adaptive_sampling
    and not bpy.data.libraries
    and not any(i.source == "FILE" and not i.packed_file for i in bpy.data.images)
)
assert not any(o.name.split(".")[0] in ("Span", "Bridge deck") for o in s.objects)
g = bpy.context.evaluated_depsgraph_get()


def ray(x, y, z, direction=(0, 0, -1), dist=30):
    return s.ray_cast(g, (x, y, z), direction, distance=dist)


def top(x):
    hit, p, _, _, o, _ = ray(x, 27.21, 10)
    assert hit, x
    return p.z


arches = []
for x in range(107, 158, 6):
    for y in [24.6, 27.21, 29.4]:
        hit, p, _, _, o, _ = ray(x, y, 1.5)
        assert hit and o.name.split(".")[0] in (
            "River",
            "Shallows",
            "Wavelets",
            "Foam",
        ), (x, y, p, o)
        assert abs(p.z + 0.35) < 0.06
        assert abs(top(x + 0.12) - 4.042) < 0.01, (top(x), x)
    for h in [0.06, 0.81, 1.55]:
        assert not ray(x, 23, h, (0, 1, 0), 8)[0], (x, h)
    arches.append(x)
for x in [98, 99.5, 101]:
    for h in [0.21, 1, 2.1]:
        # Portal and paving end at Y=30. Foliage beyond it belongs to the meadow.
        assert not ray(x, 24, h, (0, 1, 0), 6)[0], (x, h)
ramps = []
for a, b in [(78, 104), (184, 158)]:
    dx = 1 if b > a else -1
    zs = [top(a + dx * (i + 0.5) * 0.1) for i in range(260)]
    rise = [v - u for u, v in zip(zs, zs[1:])]
    assert min(rise) > -0.012 and max(rise) < 0.03, (min(rise), max(rise))
    road_delta = abs(top(a - 0.05 * dx) - zs[0])
    deck_delta = abs(top(b + 0.05 * dx) - zs[-1])
    print(road_delta, deck_delta)
    assert road_delta < 0.055 and deck_delta < 0.01
    ramps.append(
        dict(
            start=a,
            end=b,
            road_delta_m=round(road_delta, 4),
            deck_delta_m=round(deck_delta, 4),
        )
    )
report = dict(
    water_checked_at_x=arches,
    quay_clear_at_m=2.1,
    ramps=ramps,
    scene_sha256=hashlib.sha256((here / "D4.blend").read_bytes()).hexdigest(),
)
(here / "validation.json").write_text(json.dumps(report, indent=2) + "\n")
