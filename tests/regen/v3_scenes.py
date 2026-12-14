# Rules v3 (docs/RULES_V3.md) on the graybox test scenes: herb sources and cabinets go, two exit gates against the west and east walls
# and two hatch spots come in. Run once from the game folder: python3 -I tests/regen/v3_scenes.py
import os
import re

GAME = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCENES = ["graybox", "tests/plain", "tests/perks_a", "tests/perks_b", "tests/one_cauldron"]
NEW = [("Exit gate west", "ExitGate", "-21.4 1.5 17", "1.2 3 4", "FF78C8FF"),
       ("Exit gate east", "ExitGate", "21.4 1.5 -6", "1.2 3 4", "FF78C8FF"),
       ("Hatch 1", "EscapeHatch", "18 0 -19", "1 1 1", "FF8CFFC8"),
       ("Hatch 2", "EscapeHatch", "-4 0 18", "1 1 1", "FF8CFFC8")]

for name in SCENES:
    path = os.path.join(GAME, "assets", "scenes", name + ".scene")
    text = open(path).read()
    head, *ents = text.split("\nentity\n")
    kept = [e for e in ents if not re.search(r"^kind (HerbSource|Cabinet|ExitGate|EscapeHatch)$", e, re.M)]
    ids = [int(m.group(1)) for e in kept for m in [re.search(r"^id (\d+)$", e, re.M)] if m]
    nid = max(ids) + 1
    tail = kept[-1].rstrip("\n")
    kept[-1] = tail + "\n"
    for n, kind, pos, scale, color in NEW:
        kept.append("id %d\nname %s\nkind %s\nposition %s\nrotation 0 0 0 1\nscale %s\ncolor %s\nflags 0\nend\n" % (nid, n, kind, pos, scale, color))
        nid += 1
    open(path, "w").write(head + "".join("\nentity\n" + e for e in kept).replace("end\n\nentity", "end\n\nentity"))
    print(name, len(ents), "->", len(kept))
