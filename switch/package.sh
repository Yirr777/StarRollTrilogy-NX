#!/bin/bash
# Stages the SD card layout and zips it: switch/starrolltrilogy/{starrolltrilogy.nro, assets/, recompcontrollerdb.txt, README.txt,
# licenses/}. The .nro holds the program, the game's code recompiled with it, as the other N64 recompilations' Switch
# releases (and n64hub's own desktop ones) do; no ROM and no game data (pictures, sound) goes in.
#   C:\msys64\usr\bin\bash.exe -l switch/package.sh
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build-switch/mp3"
MP3=lib/mario-party-3-recomp
cd "$ROOT"
if [ ! -f "$BUILD/starrolltrilogy.nro" ]; then
    echo "package.sh: no $BUILD/starrolltrilogy.nro; run switch/build.sh first" >&2
    exit 1
fi
STAGE="$ROOT/build/switch-package"
OUT="$STAGE/switch/starrolltrilogy"
rm -rf "$STAGE"
mkdir -p "$OUT/licenses"
cp "$BUILD/starrolltrilogy.nro" "$OUT/"
cp -r $MP3/assets "$OUT/assets"
cp $MP3/recompcontrollerdb.txt "$OUT/"
cp switch/README-SD.txt "$OUT/README.txt"
cp switch/THIRD_PARTY.md "$OUT/licenses/"
cp LICENSE "$OUT/licenses/LICENSE-MARIO-PARTY-TRINITY-RECOMPILED.txt"
cp $MP3/LICENSE "$OUT/licenses/LICENSE-MARIO-PARTY-3-RECOMPILED.txt"
cp lib/mario-party-2-recomp/LICENSE "$OUT/licenses/LICENSE-MARIO-PARTY-2-RECOMPILED.txt"
cp lib/mario-party-recomp/LICENSE "$OUT/licenses/LICENSE-MARIO-PARTY-RECOMPILED.txt"
cp $MP3/lib/mario-party-engine/LICENSE "$OUT/licenses/LICENSE-MARIO-PARTY-ENGINE.txt"
cp $MP3/lib/N64ModernRuntime/COPYING "$OUT/licenses/LICENSE-N64MODERNRUNTIME.txt"
cp $MP3/lib/N64ModernRuntime/N64Recomp/LICENSE "$OUT/licenses/LICENSE-N64RECOMP.txt"
cp $MP3/lib/rt64/LICENSE "$OUT/licenses/LICENSE-RT64.txt"
cp $MP3/lib/rt64/src/contrib/plume/LICENSE "$OUT/licenses/LICENSE-PLUME.txt"
cp $MP3/lib/rt64/src/contrib/hlslpp/LICENSE "$OUT/licenses/LICENSE-HLSLPP.txt"
cp $MP3/lib/rt64/src/contrib/imgui/LICENSE.txt "$OUT/licenses/LICENSE-IMGUI.txt"
cp $MP3/lib/rt64/src/contrib/xxHash/LICENSE "$OUT/licenses/LICENSE-XXHASH.txt"
cp $MP3/lib/RecompFrontend/recompui/lib/RmlUi/LICENSE.txt "$OUT/licenses/LICENSE-RMLUI.txt"
cp switch/LICENSE-LIBNX.txt "$OUT/licenses/"
NVK_NOTICE="$ROOT/../../mp4-switch/extern/nvk-switch/NOTICE.md"
[ -f "$NVK_NOTICE" ] && cp "$NVK_NOTICE" "$OUT/licenses/NOTICE-NVK.md"
# devkitPro's portlibs ship these; the rest are listed with their source in THIRD_PARTY.md.
for lib in bzip2 freetype libpng libzstd zlib; do
    cp -r "/opt/devkitpro/portlibs/switch/licenses/switch-$lib" "$OUT/licenses/" 2>/dev/null || \
        echo "package.sh: no license folder for $lib" >&2
done
# Never ship a ROM or the copy the launcher keeps.
if find "$STAGE" -iname "*.z64" -o -iname "*.n64" -o -iname "*.v64" | grep -q .; then
    echo "package.sh: a ROM found its way into the package" >&2; exit 1
fi
mkdir -p dist
rm -f dist/StarRollTrilogy-switch.zip
if command -v zip > /dev/null; then
    (cd "$STAGE" && zip -qrX "$ROOT/dist/StarRollTrilogy-switch.zip" switch)
else
    # No zip in MSYS2 by default: Windows' Python makes it, from relative paths.
    (cd "$STAGE" && python -c "import shutil; shutil.make_archive('../../dist/StarRollTrilogy-switch', 'zip', '.', 'switch')")
fi
echo "==> dist/StarRollTrilogy-switch.zip"
