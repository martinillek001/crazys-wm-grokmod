#!/usr/bin/env python3
"""Builds GirlEditor.html, the editor and generator of girl files, from src/ and from the data of the game.

    python3 "Docs&Tools/GirlEditor/build.py"            writes GirlEditor.html
    python3 "Docs&Tools/GirlEditor/build.py" --check    only says whether GirlEditor.html is up to date

Run it again whenever traits, items, names or girls of the game change. It needs nothing but Python 3.
"""
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
RES = ROOT / "Resources"
SCRIPTS = ["core.js", "generator_data.js", "generator.js", "files.js", "ui.js"]


def squeeze(text):
    return " ".join((text or "").split())


def attributes(function):
    """The stats or skills with their short names and limits, as src/game/Constants.cpp lists them."""
    source = (ROOT / "src/game/Constants.cpp").read_text(encoding="utf-8")
    body = re.search(re.escape(function) + r"\s*\(\)\s*\{(.*?)\n\}", source, re.S).group(1)
    result = []
    for name, short, rest in re.findall(r'sAttribute\{"(\w+)",\s*"(\w+)",\s*""([^}]*)\}', body):
        limits = [int(n) for n in re.findall(r"-?\d+", rest)]
        result.append({"name": name, "short": short, "min": limits[0] if limits else 0,
                       "max": limits[1] if len(limits) > 1 else 100})
    return result


def load_traits():
    traits, groups = {}, []
    for path in sorted((RES / "Data/Traits").glob("*.xml")):
        root = ET.parse(path).getroot()
        if root.tag != "Traits":
            continue
        default = {s.get("Name"): s.get("Value") for s in root.findall("Default/Setting")}
        for el in root.findall("Trait"):
            settings = dict(default, **{s.get("Name"): s.get("Value") for s in el.findall("Properties/Setting")})
            effects = {}
            for mod in el.findall("Modifiers/Modifier"):
                kind, _, target = mod.get("Name").partition(":")
                if kind.lower() in ("stat", "skill"):
                    effects[target] = effects.get(target, 0) + int(mod.get("Value"))
            traits[el.get("Name")] = {
                "name": el.get("Name"), "file": path.stem, "desc": squeeze(el.findtext("description")),
                "fx": effects, "ex": [squeeze(x.text) for x in el.findall("Excludes")],
                # the defaults of cTraitProps: 50 % inherent, 10 % of these dormant
                "inh": float(settings.get("default:chance:inherent", 50)),
                "dor": float(settings.get("default:chance:dormant", 10)),
            }
        groups += [[squeeze(e.text) for e in g.findall("Entry") if squeeze(e.text)] for g in root.findall("TraitGroup")]
    for group in groups:
        for one in group:
            traits[one]["ex"] += [other for other in group if other != one]
    for trait in traits.values():
        trait["ex"] = sorted(set(trait["ex"]))
    return list(traits.values())


def load_items():
    items = {}
    for path in sorted((RES / "Items").glob("*.itemsx")):
        for el in ET.parse(path).getroot().iter("Item"):
            if el.get("Name"):
                items.setdefault(el.get("Name"), [el.get("Name"), el.get("Type") or "", squeeze(el.get("Desc"))])
    return sorted(items.values(), key=lambda item: item[0].lower())


def load_names(file):
    lines = (RES / "Data" / file).read_text(encoding="utf-8").splitlines()[1:]  # the first line is a comment
    return [line.strip() for line in lines if line.strip()]


def measure_girls(stats, skills):
    """What the girls of the game are like: the generator takes its numbers from here."""
    short = {s["short"].lower(): s["name"] for s in stats}
    short.update({s["name"].lower(): s["name"] for s in stats + skills})
    middles = {}
    for path in sorted((RES / "Characters").glob("*.rgirlsx")):
        for girl in ET.parse(path).getroot():
            for el in list(girl.findall("Stat")) + list(girl.findall("Skill")):
                name = short.get(el.get("Name", "").lower())
                if name:
                    middles.setdefault(name, []).append((int(el.get("Min")) + int(el.get("Max"))) / 2)
    stars = {}
    names = []
    for path in sorted((RES / "Characters/Arena Stars").glob("*.girlsx")):
        for girl in ET.parse(path).getroot().findall("Girl"):
            names.append(girl.get("Name"))
            for attr in stats + skills:
                if girl.get(attr["name"]) is not None:
                    stars.setdefault(attr["name"], []).append(int(girl.get(attr["name"])))
    league = [int(s.get("Skills")) for s in ET.parse(RES / "Data/ArenaStars.xml").getroot().findall("Star")]
    return {"types": {k: sorted(v) for k, v in middles.items()}, "stars": {k: sorted(v) for k, v in stars.items()},
            "starNames": sorted(names), "weakestStar": min(league)}


def build():
    stats, skills = attributes("get_all_stats"), attributes("get_all_skills")
    assert len(stats) == 27 and len(skills) == 22, "Constants.cpp has changed, see attributes()"
    traits = load_traits()
    texts = {f.stem[len("texts_"):]: json.loads(f.read_text(encoding="utf-8")) for f in sorted((HERE / "src").glob("texts_*.json"))}
    for language, text in texts.items():
        missing = [t["name"] for t in traits if t["name"] not in text["traits"]]
        if missing:
            print(f"No {language} text for these traits, the English one is shown:", ", ".join(missing), file=sys.stderr)
    data = {"stats": stats, "skills": skills, "traits": traits, "items": load_items(),
            "first": " ".join(load_names("RandomGirlNames.txt")), "last": " ".join(load_names("RandomLastNames.txt")),
            "girls": measure_girls(stats, skills), "texts": texts}
    packed = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    page = (HERE / "src/page.html").read_text(encoding="utf-8")
    code = "\n".join((HERE / "src" / name).read_text(encoding="utf-8") for name in SCRIPTS)
    assert "</script" not in code
    for mark, text in (("/*STYLE*/", (HERE / "src/style.css").read_text(encoding="utf-8")), ("/*DATA*/", packed),
                       ("/*CODE*/", code)):
        assert page.count(mark) == 1, mark
        page = page.replace(mark, text)
    return page


def main():
    target = HERE / "GirlEditor.html"
    page = build()
    if "--check" in sys.argv:
        same = target.exists() and target.read_text(encoding="utf-8") == page
        print("GirlEditor.html is up to date" if same else "GirlEditor.html is out of date, run build.py")
        return 0 if same else 1
    target.write_text(page, encoding="utf-8", newline="\n")
    print(f"{target} ({len(page.encode('utf-8')) // 1024} KB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
