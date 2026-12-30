#!/usr/bin/env python3
"""Builds PromptBuilder.html, which puts together prompts for pictures of girls, from src/ and from the data of the game.

    python3 "Docs&Tools/PromptBuilder/build.py"            writes PromptBuilder.html
    python3 "Docs&Tools/PromptBuilder/build.py" --check    only says whether PromptBuilder.html is up to date

Run it again whenever Resources/Data/ImageTypes.xml or ImageFiles.xml change. The Czech names, the order and the first
texts are in src/types.json. It needs nothing but Python 3.
"""
import heapq
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

HERE = Path(__file__).resolve().parent
DATA = HERE.parents[1] / "Resources" / "Data"
SCRIPTS = ["core.js", "store.js", "ui.js"]
CUTOFF = 250        # m_CostCutoff of cImageLookup: above it the game takes a default picture
DEFAULT_COST = 100  # parse_fallback in cImageLookup.cpp


def load_fallbacks():
    """What the game shows when a type is missing: {type: {stand-in: cost}}, the cheapest way within the cutoff."""
    direct = {}
    for el in ET.parse(DATA / "ImageTypes.xml").getroot().findall("Type"):
        # those for certain participants only are left out
        direct[el.get("Name")] = [(f.text.strip(), max(0, int(f.get("Cost", DEFAULT_COST))))
                                  for f in el.findall("Fallback") if not f.get("RequiredParticipants")]
    result = {}
    for start in direct:
        costs, queue = {start: 0}, [(0, start)]
        while queue:
            cost, name = heapq.heappop(queue)
            if cost > costs[name]:
                continue
            for other, more in direct[name]:
                if cost + more <= CUTOFF and cost + more < costs.get(other, CUTOFF + 1):
                    costs[other] = cost + more
                    heapq.heappush(queue, (cost + more, other))
        del costs[start]
        result[start] = costs
    return result


def load_patterns():
    return [(p.text, el.findtext("Type")) for el in ET.parse(DATA / "ImageFiles.xml").getroot().findall("FileType")
            for p in el.findall("Pattern")]


def build():
    fallbacks, patterns = load_fallbacks(), load_patterns()
    groups = json.loads((HERE / "src/types.json").read_text(encoding="utf-8"))
    known = [t["id"] for g in groups for t in g["types"]]
    assert len(known) == len(set(known)), "a type is twice in types.json"
    gone = [name for name in known if name not in fallbacks]
    assert not gone, f"types.json has types the game does not know: {gone}"
    new = [name for name in fallbacks if name not in known]
    if new:
        print("New types of the game without a Czech name, add them to src/types.json:", ", ".join(new), file=sys.stderr)
        groups.append({"name": "Nové typy", "types": [{"id": n, "cs": n, "file": n, "variants": []} for n in new]})
    for group in groups:
        for one in group["types"]:
            for file in [one["file"]] + one.get("files", []):
                hits = [kind for pattern, kind in patterns if re.fullmatch(pattern, file + "1.png", re.I)]
                assert one["id"] in hits, f"the game does not take {file}1.png for {one['id']}, but for {hits}"
            ways = fallbacks[one["id"]]
            one["missing"] = sorted(ways, key=lambda n: (ways[n], known.index(n) if n in known else 999))
            one["serves"] = sorted((n for n in fallbacks if one["id"] in fallbacks[n]), key=lambda n: fallbacks[n][one["id"]])
    packed = json.dumps(groups, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    page = (HERE / "src/page.html").read_text(encoding="utf-8")
    code = "\n".join((HERE / "src" / name).read_text(encoding="utf-8") for name in SCRIPTS)
    assert "</script" not in code
    for mark, text in (("/*STYLE*/", (HERE / "src/style.css").read_text(encoding="utf-8")), ("/*DATA*/", packed),
                       ("/*CODE*/", code)):
        assert page.count(mark) == 1, mark
        page = page.replace(mark, text)
    return page


def main():
    target = HERE / "PromptBuilder.html"
    page = build()
    if "--check" in sys.argv:
        same = target.exists() and target.read_text(encoding="utf-8") == page
        print("PromptBuilder.html is up to date" if same else "PromptBuilder.html is out of date, run build.py")
        return 0 if same else 1
    target.write_text(page, encoding="utf-8", newline="\n")
    print(f"{target} ({len(page.encode('utf-8')) // 1024} KB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
