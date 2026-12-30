# Third-party software in Star Roll (the Mario Party: Recompiled Switch build)

`starroll.nro` statically links the software below. The license texts available at packaging time are in
this folder; each project's own repository has the authoritative terms. The program as a whole is GPL-3.0, as
N64ModernRuntime and the recompilation it follows are.

| Component | License | Source |
|---|---|---|
| Mario Party: Recompiled | GPL-3.0 | https://github.com/n64hub/mario-party-recomp |
| mario-party-engine | GPL-3.0 | https://github.com/n64hub/mario-party-engine |
| N64ModernRuntime (librecomp, ultramodern) | GPL-3.0 | https://github.com/N64Recomp/N64ModernRuntime |
| N64Recomp (recomp.h) | MIT | https://github.com/N64Recomp/N64Recomp |
| RecompFrontend (recompui, recompinput) | see its repository | https://github.com/N64Recomp/RecompFrontend |
| RT64 | MIT | https://github.com/rt64/rt64 |
| plume | MIT | https://github.com/renderbag/plume |
| hlslpp | MIT | https://github.com/redorav/hlslpp |
| Dear ImGui | MIT | https://github.com/ocornut/imgui |
| xxHash | BSD 2-Clause | https://github.com/Cyan4973/xxHash |
| RmlUi | MIT | https://github.com/mikke89/RmlUi |
| lunasvg | MIT | https://github.com/sammycage/lunasvg |
| concurrentqueue | BSD 2-Clause / Boost | https://github.com/cameron314/concurrentqueue |
| nlohmann/json | MIT | https://github.com/nlohmann/json |
| miniz | MIT | https://github.com/richgel999/miniz |
| LZMA SDK | Public domain | https://www.7-zip.org/sdk.html |
| o1heap | MIT | https://github.com/pavel-kirienko/o1heap |
| sse2neon | MIT | https://github.com/DLTcollab/sse2neon |
| Zstandard | BSD 3-Clause | https://github.com/facebook/zstd |
| Mesa: NVK (mesa-switch), EGL (devkitPro) | MIT | https://github.com/danfromtico/mesa-switch |
| libdrm_nouveau | MIT | https://gitlab.freedesktop.org/mesa/drm |
| libnx | ISC, see LICENSE-LIBNX.txt | https://github.com/switchbrew/libnx |
| SDL2 | zlib | https://github.com/libsdl-org/SDL |
| FreeType | FTL | https://freetype.org |
| HarfBuzz | MIT | https://github.com/harfbuzz/harfbuzz |
| libpng | libpng | http://www.libpng.org/pub/png/libpng.html |
| zlib | zlib | https://zlib.net |
| bzip2 | bzip2 | https://sourceware.org/bzip2 |

The fonts in `assets/` (Chiaro, Noto Emoji, PromptFont) come with RecompFrontend and keep their own licenses.

The controller pictures in the button prompts are based on "Switch Button Icons and Controls" and "GameCube Button
Icons and Controls" by Zacksly (https://zacksly.itch.io), licensed under CC BY 3.0
(https://creativecommons.org/licenses/by/3.0/). Modified: logos and printed text removed, the GameCube A button
recoloured, scaled down.

Mario Party is a trademark of Nintendo. This project is not affiliated with or endorsed by Nintendo and contains no
game data: you must supply your own copy of the game.
