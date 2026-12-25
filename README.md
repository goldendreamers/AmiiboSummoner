# AmiiboSummoner

An in-game virtual amiibo picker for Nintendo Switch games, built as an `exlaunch` `subsdk9` module. Contains no Switch keys and no amiibo dumps; figure metadata comes from public [AmiiboAPI](https://amiiboapi.org) data.

> **Status & warning:** The picker has been tested **only in *The Legend of Zelda: Breath of the Wild* (Switch) on the Eglantine emulator**. Amiibo app-area saves, clock offset, other games, other emulators (Ryujinx, Yuzu, Eden, Citron), and real Switch hardware (Atmosphère) are **untested**.
>
> **Back up your game saves before using this mod**, especially before trying optional SD save persistence or `clock_offset_days`.

## Controls

- **Open picker:** automatically on an in-game amiibo scan, or manually with **L + R + D-pad Down**
- **Up / Down:** move selection
- **Left / Right:** page up / down
- **L / R:** switch series tab
- **A:** summon selected amiibo
- **B:** close picker

## Install (from release zip)

Close the game before installing, and back up your saves first. The release archive contains `AmiiboSummoner/exefs/subsdk9`.

> **Conflict note:** Only one `subsdk9` module can be active per game. Do not overwrite another mod's `subsdk9`.

- **Eglantine / Yuzu / Eden / Citron** *(only Eglantine + BotW tested)*:
  Extract the `AmiiboSummoner` folder into your emulator's mod directory for the game's Title ID (for BotW Switch: `01007EF00011E000`):
  `<emulator_data_dir>/load/01007EF00011E000/AmiiboSummoner/exefs/subsdk9`
  (On Linux, Eglantine's default data directory is `~/.local/share/eglantine`.)
- **Ryujinx** *(untested)*:
  Extract the `AmiiboSummoner` folder into:
  `<ryujinx_data_dir>/mods/contents/01007ef00011e000/AmiiboSummoner/exefs/subsdk9`
- **Atmosphère (real Switch hardware)** *(untested)*:
  Copy `AmiiboSummoner/exefs/subsdk9` to your SD card at:
  `sd:/atmosphere/contents/01007EF00011E000/exefs/subsdk9`
  (Skip if another mod already provides `subsdk9` in that folder.)

## Uninstall

Close the game, then delete the installed files:

- **Eglantine / Yuzu / Eden / Citron / Ryujinx:** delete the `AmiiboSummoner` folder from the game's mod directory.
- **Atmosphère:** delete `sd:/atmosphere/contents/<TITLE_ID>/exefs/subsdk9` (only if it is AmiiboSummoner's `subsdk9`).
- *(Optional)* If you used SD card saves or config, delete `sd:/amiibo_summoner/`.

If you installed from source with `tools/deploy.py`, run:

```bash
python3 tools/deploy.py <TITLE_ID> --target <target> --remove
```

## Optional SD Card Files (`sd:/amiibo_summoner/`) *(untested)*

- `saves/<amiibo_id>.bin`: stores game data written to a figure's application area. A figure with saved data keeps its UID; otherwise each summon gets a new random UID.
- `config.json`:
  ```json
  {"persistent_uid": false, "clock_offset_days": 0}
  ```
  `clock_offset_days` shifts the clock value returned to the game and can affect other timed events. Back up your game saves before enabling it.

## Build from Source

Requires [devkitPro](https://devkitpro.org/) (`devkitA64` and `libnx`) installed at `/opt/devkitpro`:

```bash
DEVKITPRO=/opt/devkitpro make -j8
```

This produces `deploy/subsdk9`.

Optional commands:

```bash
python3 tools/build_db.py        # refresh data/amiibo_db.json from AmiiboAPI
python3 tools/gen_header.py      # regenerate source/program/amiibo_db.inc
g++ -std=c++20 tests/test_core.cpp -o /tmp/test_core && /tmp/test_core
g++ -std=c++20 tests/test_arena.cpp -o /tmp/test_arena && /tmp/test_arena
```

Helper installer script (skips titles that already have another mod's `subsdk9`):

```bash
python3 tools/deploy.py 01007EF00011E000                      # Eglantine (default)
python3 tools/deploy.py <TITLE_ID> --target ryujinx           # untested
python3 tools/deploy.py <TITLE_ID> --target atmosphere --root /path/to/sd  # untested
python3 tools/deploy.py <TITLE_ID> --remove
```

## Credits & Licenses

This repository is licensed under the **GNU General Public License v2.0** (see [LICENSE](LICENSE)).

- [exlaunch](https://github.com/shadowninja108/exlaunch) — GPL-2.0 (includes components from [Atmosphère-NX](https://github.com/Atmosphere-NX/Atmosphere) [GPL-2.0], [oss-rtld](https://github.com/Thog/oss-rtld) by Thog [ISC, `source/rtld/LICENSE.txt`], [libnx](https://github.com/switchbrew/libnx) [ISC], and [And64InlineHook](https://github.com/Rprop/And64InlineHook) by Rprop [MIT])
- [ImGui-nvn](https://github.com/Totgocpro/ImGui-nvn) — GPL-2.0 (NVN Dear ImGui backend and hook flow)
- [smo-lunakit](https://github.com/Amethyst-szs/smo-lunakit) — GPL-2.0 (precompiled NVN shader binary `imgui.bin` embedded in `source/imgui_backend/imgui_shader_bin.h`, with matching GLSL sources in `shaders/imgui_vsh.glsl` and `shaders/imgui_fsh.glsl`)
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut — MIT (`source/imgui/LICENSE.txt`)
- Community `nvn` C++ and `nn` headers from [ImGui-nvn](https://github.com/Totgocpro/ImGui-nvn) (building on community NVN/Horizon header reconstructions)
- Amiibo catalog metadata from [AmiiboAPI](https://amiiboapi.org)

## AI Disclosure

AI disclosure: the code for this mod was written by Claude (Anthropic's AI) at my direction. I tested it in game. Publishing and page text were prepared with Gemini in Antigravity. It reuses open-source work listed in the credits.
