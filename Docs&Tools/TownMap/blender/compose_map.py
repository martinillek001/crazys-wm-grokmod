"""Compose a map preview the way the game draws it: background, then sprites by sort_y, each with its aura.

    python3 compose_map.py <map dir> <sprite dir> <aura dir> <out.png> [--districts <font.ttf>]

<sprite dir> holds <name>.png and <name>.json of every building (the full renders); <aura dir> holds aura_owned/ and
aura_free/. A sprite or aura that is missing is left out with a note. --districts also draws the outline and the name
of each district, as the Districts filter of the map is meant to show them. Needs Pillow.
"""
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

# demo state: the player owns the Golden Rose and his house, the next brothel lot and the free buildings are for sale,
# the rivals run their brothels (no aura: they cannot be bought), the last brothel lot is not open yet
STATE = {"golden_rose": "owned", "player_house": "owned", "brothel_6": "free", "brothel_7": None,
         "arena": "free", "centre": "free", "studio": "free", "clinic": "free", "farm": "free",
         "workshop": "free", "school": "free"}
# one light tint per district, only so that the preview tells them apart; the game tints them by who holds them
DISTRICT_TINTS = {"rose": (255, 80, 150), "upper": (120, 140, 255), "market": (255, 200, 60), "lower": (150, 110, 70),
                  "harbour": (60, 200, 220)}
DISTRICT_NAMES = {"rose": "Rose Street", "upper": "Upper Town", "market": "Market", "lower": "Lower Town",
                  "harbour": "Harbour"}


def main(argv):
    if len(argv) < 5:
        print(__doc__)
        return 1
    mapdir, sprdir, auradir, out = argv[1:5]
    font_path = argv[argv.index("--districts") + 1] if "--districts" in argv else None
    lay = json.load(open(os.path.join(mapdir, "map_layout.json")))
    px = lay["map_px_per_m"]
    canvas = Image.open(os.path.join(mapdir, "map_bg.png")).convert("RGBA")
    # the buildings and the decor sprites (houses and trees in front of lots) in one depth order
    items = [(lot["sort_y"], name, lot, False) for name, lot in lay["lots"].items()]
    items += [(d["sort_y"], d["sprite"], d, True) for d in lay.get("decor", [])]
    for _, name, lot, is_decor in sorted(items, key=lambda item: item[0]):
        if not is_decor and name in STATE and STATE[name] is None:
            continue
        meta_path = os.path.join(sprdir, name + ".json")
        if not os.path.exists(meta_path):
            print("no sprite for", name)
            continue
        meta = json.load(open(meta_path))
        s = px / meta["px_per_m"] * (lot.get("scale", 1.0) if is_decor else 1.0)
        w, h = round(meta["width"] * s), round(meta["height"] * s)
        x = round(lot["origin_px"][0] - meta["anchor_px"][0] * s)
        y = round(lot["origin_px"][1] - meta["anchor_px"][1] * s)
        layers = [os.path.join(sprdir, name + ".png")]
        if not is_decor and STATE.get(name):
            layers.append(os.path.join(auradir, "aura_" + STATE[name], name + ".png"))
        for path in layers:
            if not os.path.exists(path):
                print("missing", path)
                continue
            layer = Image.open(path).convert("RGBA").resize((w, h), Image.LANCZOS)
            canvas.alpha_composite(layer, (x, y)) if x >= 0 and y >= 0 else canvas.paste(layer, (x, y), layer)
    if font_path and "districts" in lay:
        overlay = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
        draw = ImageDraw.Draw(overlay)
        size = max(12, round(px * 1.6))
        font = ImageFont.truetype(font_path, size)
        for key, district in lay["districts"].items():
            polygon = [tuple(p) for p in district["polygon_px"]]
            draw.polygon(polygon, fill=DISTRICT_TINTS.get(key, (255, 255, 255)) + (46,))
        tinted = Image.alpha_composite(canvas, overlay)
        overlay = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
        draw = ImageDraw.Draw(overlay)
        for key, district in lay["districts"].items():
            polygon = [tuple(p) for p in district["polygon_px"]]
            draw.polygon(polygon, outline=(255, 226, 160, 200), width=max(2, round(px / 6)))
        for key, district in lay["districts"].items():
            lx, ly = district["label_px"]
            text = DISTRICT_NAMES.get(key, key)
            box = draw.textbbox((lx, ly), text, font=font, anchor="mm")
            pad = size * .35
            draw.rounded_rectangle((box[0] - pad, box[1] - pad, box[2] + pad, box[3] + pad), radius=pad,
                                   fill=(20, 17, 26, 200))
            draw.text((lx, ly), text, font=font, anchor="mm", fill=(243, 233, 216, 255))
        canvas = Image.alpha_composite(tinted, overlay)
    canvas.convert("RGB").save(out)
    print("ok", out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
