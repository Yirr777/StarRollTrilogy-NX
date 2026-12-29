First release of Star Roll Trilogy: n64hub's [Mario Party Trinity: Recompiled](https://github.com/n64hub/mario-party-trinity-recomp) as Nintendo Switch homebrew. Mario Party 3's party with Mario Party 1's and 2's boards and minigames, the three games recompiled natively into one program. It follows [Star Roll](https://github.com/Yirr777/StarRoll-NX), [Star Roll 2](https://github.com/Yirr777/StarRoll2-NX) and [Star Roll 3](https://github.com/Yirr777/StarRoll3-NX), and has the same Switch features.

**You need your own copies of all three games** (USA). This release contains no ROM and no game data: the games are read from your ROMs.

## Features

- **Native resolution in each mode:** 720p handheld, 1080p docked, in 16:9 widescreen.
- **A steady 30 fps** (the game's own rate) by default: Framerate Auto picks the steadiest rate for the dock, the charger or the battery. 60 fps interpolation is optional (Framerate: Display).
- **Nintendo Switch Online's N64 layout:** Pro Controller, Joy-Con in pairs or held sideways, and the original GameCube controller through Nintendo's adapter. Button prompts follow the controller.
- **Up to four players**, also in handheld mode. The system's controller screen opens when controllers change, or from Controls > Connect Controllers.
- **German, French and Spanish** for Mario Party 3's text, from its European ROM placed beside the others. Language: Auto follows the console. Mario Party 1's and 2's parts stay in English.
- **Power profiles like sys-clk's:** in handheld the GPU runs at 460.8 MHz on the battery and 768 MHz on a charger. Turn this off in Graphics > Faster GPU in Handheld.
- **HD texture packs** in RT64's format in `sd:/switch/starrolltrilogy/textures/` (docked only by default).
- **Fast-forward** for the computer players' turns: hold the right stick's button. The game's own skips (Startup Logos and others) are in General.
- **Video capture** from the HOME menu forwarder, save backups, logs of the last runs, and a check for new releases on GitHub.

## Install

1. Extract `StarRollTrilogy-switch.zip` to the root of your SD card (this creates `sd:/switch/starrolltrilogy/`).
2. Copy your *Mario Party*, *Mario Party 2* and *Mario Party 3* (USA) ROMs there, beside `starrolltrilogy.nro` (.z64, .n64 or .v64, any names). SHA-1 of each .z64: MP1 `1159bd56730094bfc71be30113e1cfc8bacf34f3`, MP2 `166eda1c05670d337e2c3f15a5db528ae1e5d6e3`, MP3 `6beb80ff822b96bcf85dcdb512e8b2b7969d8259`. For Mario Party 3's other languages, add *Mario Party 3 (Europe) (En,Fr,De,Es)* beside them.
3. Hold **R** while opening any installed game to open the Homebrew Menu in title mode, then start Star Roll Trilogy. It will not run from the Album.

**HOME menu icon (optional):** install `StarRollTrilogy-forwarder.nsp` with DBI or Goldleaf (needs up-to-date sigpatches). It starts the game with full memory, without holding R, and allows video capture.

## Known problems

- The first time a scene appears it can stutter for a moment while its shaders compile. They are kept on the SD card, so it happens once.
- No screenshot or recording notice shows on screen, though both are saved to the Album.
- The settings menu takes a moment to draw a tab when switching with L and R.
- Rewind and save states, which the PC version has, are not on Switch.

## Reporting bugs

Include `sd:/switch/starrolltrilogy/log.txt` and the newest file in `sd:/atmosphere/crash_reports/`.

## Credits

Built on [Mario Party Trinity: Recompiled](https://github.com/n64hub/mario-party-trinity-recomp) and the three games' recomps by n64hub, with [N64Recomp](https://github.com/N64Recomp/N64Recomp), [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime), [RT64](https://github.com/rt64/rt64) and Mesa's NVK driver for Switch. See the README for the full list and licenses.

Mario Party is a trademark of Nintendo. This project is not affiliated with Nintendo or with n64hub.
