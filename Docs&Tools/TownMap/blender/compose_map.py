"""Compose a map preview the way the engine will draw it: background, then sprites by sort_y, each with its aura.

    python3 compose_map.py <map_dir> <sprite_dir> <aura_dir> <out.png>
"""
import json, os, subprocess, sys

mapdir, sprdir, auradir, out = sys.argv[1:5]
lay = json.load(open(os.path.join(mapdir, "map_layout.json")))
PX = lay["map_px_per_m"]
# demo ownership state: brothels 1-4 owned, 5 for sale, 6-7 not unlocked yet
STATE = {"golden_rose": "owned", "brothel_2": "owned", "brothel_3": "owned", "brothel_4": "owned", "brothel_5": "free",
         "brothel_6": None, "brothel_7": None, "arena": "owned", "centre": "owned", "player_house": "owned",
         "studio": "free", "clinic": "free", "farm": "free"}
cmd = ["convert", os.path.join(mapdir, "map_bg.png")]
for name, lot in sorted(lay["lots"].items(), key=lambda kv: kv[1]["sort_y"]):
    if name in STATE and STATE[name] is None:
        continue
    meta = json.load(open(os.path.join(sprdir, name + ".json")))
    s = PX / meta["px_per_m"]
    w, h = round(meta["width"] * s), round(meta["height"] * s)
    x = round(lot["origin_px"][0] - meta["anchor_px"][0] * s)
    y = round(lot["origin_px"][1] - meta["anchor_px"][1] * s)
    layers = [os.path.join(sprdir, name + ".png")]
    st = STATE.get(name)
    if st:
        layers.append(os.path.join(auradir, "aura_" + st, name + ".png"))
    for f in layers:
        cmd += ["(", f, "-filter", "Lanczos", "-resize", f"{w}x{h}!", ")", "-geometry", f"+{x}+{y}", "-composite"]
cmd += ["-depth", "8", out]
subprocess.run(cmd, check=True)
print("ok", out)
