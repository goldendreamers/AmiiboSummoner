#!/usr/bin/env python3
"""Install or remove AmiiboSummoner for chosen games. Never overwrites another mod's subsdk9."""
import argparse, filecmp, pathlib, re, shutil, sys

MOD = "AmiiboSummoner"
BUILD = pathlib.Path(__file__).resolve().parent.parent / "deploy/subsdk9"
DEFAULT_ROOT = {
    "eglantine": "~/.local/share/eglantine", "yuzu": "~/.local/share/yuzu",
    "eden": "~/.local/share/eden", "citron": "~/.local/share/citron",
    "ryujinx": "~/.config/Ryujinx", "atmosphere": None,
}

def paths(target, root, title):
    """(our exefs dir, directory holding every mod for this title, glob for their subsdk9)"""
    if target == "atmosphere":
        base = root / "atmosphere/contents" / title
        return base / "exefs", base, "exefs/subsdk9"
    if target == "ryujinx":
        base = root / "mods/contents" / title.lower()
    else:
        base = root / "load" / title
    return base / MOD / "exefs", base, "*/exefs/subsdk9"

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("title", nargs="+", help="16-digit title ID")
    p.add_argument("--target", choices=DEFAULT_ROOT, default="eglantine")
    p.add_argument("--root", help="emulator data dir, or SD card root for atmosphere")
    p.add_argument("--remove", action="store_true")
    a = p.parse_args()
    root = a.root or DEFAULT_ROOT[a.target]
    if not root:
        p.error("--root <SD card> is required for atmosphere")
    root = pathlib.Path(root).expanduser()
    if not root.is_dir():
        p.error(f"{root} does not exist")
    if not a.remove and not BUILD.is_file():
        p.error("build first: DEVKITPRO=/opt/devkitpro make")

    failed = 0
    for title in (t.upper() for t in a.title):
        if not re.fullmatch(r"0100[0-9A-F]{12}", title):
            print(f"{title}: not a Switch title ID"); failed += 1; continue
        exefs, base, pattern = paths(a.target, root, title)
        ours = exefs / "subsdk9"
        marker = exefs / ".amiibo-summoner"  # proves an Atmosphere subsdk9 is ours
        if a.remove:
            if a.target == "atmosphere" and not marker.exists():
                print(f"{title}: not installed by this tool, left alone"); continue
            ours.unlink(missing_ok=True); marker.unlink(missing_ok=True)
            if a.target != "atmosphere" and exefs.is_dir() and not any(exefs.iterdir()):
                exefs.rmdir(); exefs.parent.rmdir()
            print(f"{title}: removed"); continue
        others = [f for f in base.glob(pattern)
                  if not (f.parent / marker.name).exists() and f != ours]
        if a.target == "atmosphere" and ours.exists() and not marker.exists() and not filecmp.cmp(ours, BUILD, False):
            others.append(ours)
        if others:
            print(f"{title}: SKIPPED, another mod owns subsdk9: {others[0]}"); failed += 1; continue
        exefs.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(BUILD, ours)
        marker.touch()
        print(f"{title}: installed to {ours}")
    return 1 if failed else 0

if __name__ == "__main__":
    sys.exit(main())
