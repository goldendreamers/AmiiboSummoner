#!/usr/bin/env python3
"""Write data/amiibo_db.json from public AmiiboAPI metadata (no keys, no dumps)."""
import json, pathlib, urllib.request

URL = "https://amiiboapi.org/api/amiibo/"
ZELDA, MARIO = ["The Legend of Zelda"], ["Super Mario"]
# Title ID -> game series pinned at the top of the picker
TITLES = {
    "01007EF00011E000": ZELDA, "0100F2C0115B6000": ZELDA, "01002DA013484000": ZELDA,
    "01006BB00C6F0000": ZELDA, "01008CF01BAAC000": ZELDA, "01002B00111A2000": ZELDA,
    "0100000000010000": MARIO, "0100DCA0064A6000": MARIO,
    "01006A800016E000": ["Super Smash Bros."],
}

def main():
    req = urllib.request.Request(URL, headers={"User-Agent": "amiibo-summoner"})
    with urllib.request.urlopen(req, timeout=60) as r:
        items = json.load(r)["amiibo"]
    out = sorted(({"id": a["head"] + a["tail"], "name": a["name"], "series": a["amiiboSeries"],
                   "game": a["gameSeries"], "character": a["character"], "type": a["type"]}
                  for a in items), key=lambda x: (x["series"], x["name"]))
    assert len(out) > 500 and all(len(x["id"]) == 16 for x in out), "unexpected API data"
    path = pathlib.Path(__file__).resolve().parent.parent / "data/amiibo_db.json"
    path.write_text(json.dumps({"titles": TITLES, "amiibo": out}, ensure_ascii=False, separators=(",", ":")))
    print(len(out), "amiibo,", path.stat().st_size, "bytes; games:",
          sum(x["game"] == "The Legend of Zelda" for x in out), "Zelda")

if __name__ == "__main__":
    main()
