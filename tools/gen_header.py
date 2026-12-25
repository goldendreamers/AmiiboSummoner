#!/usr/bin/env python3
"""data/amiibo_db.json -> source/program/amiibo_db.inc (catalog embedded in subsdk9)."""
import json, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
db = json.loads((root / "data/amiibo_db.json").read_text())
q = lambda s: json.dumps(s, ensure_ascii=False)
series = sorted({a["series"] for a in db["amiibo"]})
out = ["static const char* const kSeries[] = {%s};" % ",".join(map(q, series)),
       "static const Entry kAmiibo[] = {"]
out += ["{0x%sull,%s,%d,%s}," % (a["id"], q(a["name"]), series.index(a["series"]), q(a["game"])) for a in db["amiibo"]]
out += ["};", "static const Pin kPins[] = {"]
out += ["{0x%sull,%s}," % (t, q(g)) for t, gs in db["titles"].items() for g in gs]
out += ["};"]
(root / "source/program/amiibo_db.inc").write_text("\n".join(out) + "\n")
