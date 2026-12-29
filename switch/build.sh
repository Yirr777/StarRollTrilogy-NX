#!/bin/bash
# Builds the Nintendo Switch .nro of Star Roll Trilogy (Mario Party Trinity: Recompiled for Switch): Mario Party 3 as
# the host, with Mario Party 2 and Mario Party 1 linked in as guests, as tools/build.sh does on Linux.
#
# Needs MSYS2 with devkitPro (switch-dev, switch-sdl2, switch-freetype), the UCRT64 toolchain (gcc, cmake, ninja,
# clang, lld) and the NVK driver from mp4-switch (extern/nvk-switch). Run it from a path without characters outside
# ASCII (dxc.exe, ld and CMake's git calls break on them):
#   C:\msys64\usr\bin\bash.exe -l <checkout>/switch/build.sh
#
# 1. Patches each game's lib/: N64Recomp-browser's patches, the Switch patches (switch/patches/, the same for the three
#    games, whose runtimes are pinned alike), the game's own Switch changes (switch/games/<game>.patch) and Trinity's
#    runtime patches as they go on after the Switch ones (switch/runtime/).
# 2. Builds the host tools once: N64Recomp, RSPRecomp and file_to_c.
# 3. Generates each game's code from its ROM (roms/marioparty{,2,3}.us.z64 or the same name in its recomp's roms/):
#    RecompiledFuncs/ and RecompiledPatches/. ROM-derived code is ignored by git and must never be committed or
#    distributed.
# 4. Builds MP2 and MP1 for the Switch, each its game code only (not its main.cpp, nor its engine's netplay), and links
#    each into one object, build-switch/<p>_all.o, its own names made local (tools/build.sh's guest(), the same steps
#    with devkitA64's binutils).
# 5. Configures and builds MP3 with cmake/inject.cmake and the guests' objects: build-switch/mp3/starrolltrilogy.nro.
#
# STAGE=patches stops after step 1, STAGE=guests after step 4.
set -eo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
cd "$ROOT"

UCRT=/c/msys64/ucrt64/bin
host() { env MSYSTEM=UCRT64 PATH="$UCRT:/usr/bin:$PATH" "$@"; }
step() { echo "== $* ($(date +%T))"; }

MP3=lib/mario-party-3-recomp
MP2=lib/mario-party-2-recomp
MP1=lib/mario-party-recomp

# 1. Patches, each applied once: build/patch-stamps/ keeps the hash of each one applied. A changed patch needs a fresh
# checkout of what it patches.
mkdir -p build/patch-stamps
apply_patch() { # <patch> <dir>
    local stamp="build/patch-stamps/$(echo "$2" | tr '/' '_')-$(basename "$1")"
    local hash; hash="$(sha1sum "$1" | cut -d' ' -f1)"
    if [ -f "$stamp" ]; then
        [ "$(cat "$stamp")" = "$hash" ] && return
        echo "$1 changed since it was applied to $2: check that out again and remove $stamp"; exit 1
    fi
    git -C "$2" apply --whitespace=nowarn "$1"
    echo "$hash" > "$stamp"
    echo "patched $2 with $(basename "$1")"
}
step "patches"
for game in $MP3 $MP2 $MP1; do
    WEB="$ROOT/$game/lib/N64Recomp-browser/patches"
    apply_patch "$WEB/rt64.patch" $game/lib/rt64
    apply_patch "$WEB/plume.patch" $game/lib/rt64/src/contrib/plume
    apply_patch "$WEB/hlslpp.patch" $game/lib/rt64/src/contrib/hlslpp
    apply_patch "$WEB/N64ModernRuntime.patch" $game/lib/N64ModernRuntime
    apply_patch "$WEB/N64Recomp.patch" $game/lib/N64ModernRuntime/N64Recomp
    apply_patch "$WEB/RecompFrontend.patch" $game/lib/RecompFrontend
    for p in "$HERE"/patches/*.patch; do
        name="$(basename "$p" .patch)"; name="${name#switch-}"
        case "$name" in
            rt64) dir=lib/rt64 ;;
            plume) dir=lib/rt64/src/contrib/plume ;;
            N64ModernRuntime) dir=lib/N64ModernRuntime ;;
            N64Recomp) dir=lib/N64ModernRuntime/N64Recomp ;;
            RmlUi) dir=lib/RecompFrontend/recompui/lib/RmlUi ;;
            RecompFrontend) dir=lib/RecompFrontend ;;
            mario-party-engine) dir=lib/mario-party-engine ;;
            *) echo "unknown patch $p"; exit 1 ;;
        esac
        apply_patch "$p" $game/$dir
    done
done
apply_patch "$HERE/games/mp3.patch" $MP3
apply_patch "$HERE/games/mp2.patch" $MP2
apply_patch "$HERE/games/mp1.patch" $MP1
# Trinity's runtime patches (tools/apply_runtime_patches.sh), each as it goes on after the Switch ones.
apply_patch "$HERE/runtime/slots.patch" $MP3/lib/N64ModernRuntime
apply_patch "$HERE/runtime/renderer.patch" $MP3/lib/RecompFrontend
for game in $MP3 $MP2 $MP1; do
    git -C $game/lib/mario-party-engine grep -q reason_terminated HEAD -- src/process_threads.cpp ||
        apply_patch "$HERE/runtime/engine.patch" $game/lib/mario-party-engine
done
apply_patch "$HERE/runtime/launcher.patch" $MP3
apply_patch "$HERE/runtime/config.patch" $MP3
[ "$STAGE" = patches ] && exit 0

# 2. Host tools, from MP3's N64Recomp (the three games pin the same one).
step "host tools"
mkdir -p build
if [ ! -f build/n64recomp/build.ninja ]; then
    host cmake -S $MP3/lib/N64ModernRuntime/N64Recomp -B build/n64recomp -G Ninja -DCMAKE_BUILD_TYPE=Release > build/n64recomp.log
fi
host ninja -C build/n64recomp N64RecompCLI RSPRecomp >> build/n64recomp.log
N64RECOMP="$ROOT/build/n64recomp/N64Recomp.exe"
RSPRECOMP="$ROOT/build/n64recomp/RSPRecomp.exe"
FILE_TO_C="$ROOT/build/host/file_to_c.exe"
if [ ! -f "$FILE_TO_C" ]; then
    mkdir -p build/host
    host "$UCRT/g++" -O2 -std=c++17 -static -o "$FILE_TO_C" $MP3/lib/rt64/src/tools/file_to_c/file_to_c.cpp
fi

# 3. Each game's code from its ROM, and its patches. The combined program's own patches go in first
# (tools/guest_patches.sh, tools/mp3_patches.sh).
bash tools/guest_patches.sh mp2 in
bash tools/guest_patches.sh mp1 in
bash tools/mp3_patches.sh in
recompile() { # <game dir> <rom> <rsp toml> <patches symbol>
    local game=$1 rom=$2 rsp=$3 sym=$4
    step "$game: recompile"
    if [ ! -f $game/roms/$rom ]; then
        if [ -f roms/$rom ]; then mkdir -p $game/roms && cp roms/$rom $game/roms/$rom
        else echo "Put the ROM at roms/$rom"; exit 1; fi
    fi
    (
        cd $game
        mkdir -p build
        if [ ! -f RecompiledFuncs/funcs.h ] || [ us.toml -nt RecompiledFuncs/funcs.h ]; then
            rm -rf RecompiledFuncs && mkdir RecompiledFuncs
            host "$N64RECOMP" us.toml > build/recomp.log 2>&1 || { tail -20 build/recomp.log; exit 1; }
            host "$RSPRECOMP" $rsp >> build/recomp.log 2>&1 || { tail -20 build/recomp.log; exit 1; }
        fi
        # msys2's ld.lld drives MinGW's linker unless told the emulation.
        host make -C patches CC=clang LD="ld.lld -m elf32btsmip" -s
        if [ ! -f RecompiledPatches/patches.c ] || [ patches/patches.elf -nt RecompiledPatches/patches.c ] || [ patches.toml -nt RecompiledPatches/patches.c ]; then
            mkdir -p RecompiledPatches
            host "$N64RECOMP" patches.toml > build/patches-recomp.log 2>&1 || { tail -20 build/patches-recomp.log; exit 1; }
            "$FILE_TO_C" patches/patches.bin $sym RecompiledPatches/patches_bin.c RecompiledPatches/patches_bin.h
        fi
    )
}
recompile $MP2 marioparty2.us.z64 aspMain.us.toml marioparty2_patches_bin
recompile $MP1 marioparty.us.z64 aspMain.us.toml marioparty_patches_bin
recompile $MP3 marioparty3.us.z64 n_aspMain.us.toml marioparty_patches_bin

# 4. and 5. The Switch builds.
export DEVKITPRO=/opt/devkitpro
export PATH="/opt/devkitpro/tools/bin:/opt/devkitpro/devkitA64/bin:/usr/bin:$PATH"
# MSYS turns a lone "/Fo" (dxc's output flag, as lib/rt64's shader rules pass it) into a path under C:/msys64, and dxc
# then fails to find its input: leave it alone.
export MSYS2_ARG_CONV_EXCL="/Fo"
BUILD="$ROOT/build-switch"
mkdir -p "$BUILD"
NM=aarch64-none-elf-nm OBJCOPY=aarch64-none-elf-objcopy LD=aarch64-none-elf-ld SIZE=aarch64-none-elf-size
# NVK's libvulkan.a defines every vk* entry point, as volk (plume's loader) does with its function pointers: plume reaches
# the driver through vk_icdGetInstanceProcAddr only, so NVK's own vk* are renamed to nvk_vk* in a private copy.
NVK_LIB="$ROOT/../../mp4-switch/extern/nvk-switch/lib/libvulkan.a"
if [ ! -f "$BUILD/libvulkan_nvk.a" ] || [ "$NVK_LIB" -nt "$BUILD/libvulkan_nvk.a" ]; then
    $NM -g --defined-only "$NVK_LIB" 2>/dev/null | awk '$3 ~ /^vk[A-Z]/ {print $3" nvk_"$3}' | sort -u > "$BUILD/nvk_rename.txt"
    $OBJCOPY --redefine-syms="$BUILD/nvk_rename.txt" "$NVK_LIB" "$BUILD/libvulkan_nvk.a"
fi
switch_args=(-G Ninja -DCMAKE_TOOLCHAIN_FILE="$ROOT/../../mp4-switch/platforms/switch/toolchain-switch.cmake"
    -DCMAKE_BUILD_TYPE=Release -DMP_FILE_TO_C="$FILE_TO_C" -DMP_SWITCH_DIR="$ROOT/switch"
    -DMP_HOST_N64RECOMP="$ROOT/build/n64recomp/N64Recomp" -DMP_NVK_LIB="$BUILD/libvulkan_nvk.a")

# A guest (tools/build.sh's guest(), there with LLVM's tools): its game code built for the Switch, linked into one
# object with its own names made local, the names src/ calls renamed <p>_*.
guest() { # <dir> <target> <p> <name> <exports>
    local dir=$1 target=$2 p=$3 name=$4 exports=${5:-}
    local b="$BUILD/$p"
    step "$name: build for the Switch"
    if [ ! -f "$b/build.ninja" ]; then
        cmake -S $dir -B "$b" "${switch_args[@]}" "-DCMAKE_PROJECT_${target}_INCLUDE=$ROOT/cmake/guest_natives.cmake" \
            > "$BUILD/$p-cmake.log" 2>&1 || { tail -20 "$BUILD/$p-cmake.log"; exit 1; }
    fi
    # Its game's objects (not its main.cpp, nor its embedded icons, nor its engine's netplay, which is MP3's: the
    # program's one), its patches and its recompiled code: not its program, which is never linked.
    local objs
    objs=$(ninja -C "$b" -t targets all | awk -F: '{ print $1 }' | grep "^CMakeFiles/$target.dir/.*\.o$" |
        grep -v -e '/src/main/main\.o$' -e '_bytes\.o$' -e 'window_icon_bmp\.o$' -e '/mario-party-engine/src/netplay/' | sort -u)
    ninja -C "$b" PatchesLib RecompiledFuncs $objs > "$BUILD/$p-build.log" 2>&1 ||
        { grep -E ' error|FAILED|undefined' "$BUILD/$p-build.log" | head -20; exit 1; }

    step "$name: one object of its game"
    local patches="$b/libPatchesLib.a" funcs="$b/libRecompiledFuncs.a" list=() o survey sym renames own mp3_name def i
    for o in $objs; do list+=("$b/$o"); done
    survey=$(printf '%s\n' "${list[@]}" | grep '/survey\.o$' || true)
    $OBJCOPY --redefine-sym mp_survey_goto=${p}_survey_goto "${survey:?no survey.o}" "$BUILD/${p}_survey.o"
    for i in "${!list[@]}"; do [ "${list[i]}" = "$survey" ] && list[i]="$BUILD/${p}_survey.o"; done
    local settings=()
    while read -r own mp3_name; do
        def=$($NM -A --defined-only "${list[@]}" | awk -v n="$own" '$NF == n { sub(/:[^:]*$/, "", $1); print $1 }')
        [ "$(echo "$def" | grep -c .)" = 1 ] || { echo "$name: '$own' is not defined once: [$def]"; exit 1; }
        def=$(cygpath -u "$def") # nm, a Windows program, names it C:/...
        $OBJCOPY --redefine-sym "$own=unused_${p}_$own" "$def" "$BUILD/${p}_setting_$own.o"
        for i in "${!list[@]}"; do [ "${list[i]}" = "$def" ] && list[i]="$BUILD/${p}_setting_$own.o"; done
        settings+=("$own" "$mp3_name")
    done < <(awk -v p="$p" '$1 == p { print $2, $3 }' tools/guest_settings.txt)
    $LD -r -o "$BUILD/${p}_raw.o" "${list[@]}" --whole-archive "$patches" "$funcs" --no-whole-archive
    $NM -u "$BUILD/${p}_raw.o" | grep ' mp_survey_goto$' > /dev/null || { echo "${p}_all.o: no call of mp_survey_goto left to hook"; exit 1; }
    renames=(--redefine-sym mp_survey_goto=${p}_goto_hook)
    for ((i = 0; i < ${#settings[@]}; i += 2)); do
        own=${settings[i]} mp3_name=${settings[i + 1]}
        $NM -u "$BUILD/${p}_raw.o" | grep " $own\$" > /dev/null || { echo "${p}_all.o: no call of $own left to MP3's"; exit 1; }
        [ "$own" = "$mp3_name" ] || renames+=(--redefine-sym "$own=$mp3_name")
        echo "  $own -> MP3's $mp3_name"
    done
    local name_
    for name_ in register_overlays register_patches recomp_entrypoint get_entrypoint_address aspMain_run init_netplay \
        set_play_aspect_source; do
        sym=$($NM --defined-only "$BUILD/${p}_raw.o" | awk '$2 == "T" || $2 == "W" { print $3 }' |
            grep -E "(^|[0-9])${name_}(E?v|Ev|E?P[A-Za-z0-9_]*)?$" || true)
        [ "$(echo "$sym" | grep -c .)" = 1 ] || { echo "${p}_all.o: '$name_' is not one function: [$sym]"; exit 1; }
        renames+=(--redefine-sym "$sym=${p}_$name_")
        echo "  $sym -> ${p}_$name_"
    done
    for name_ in $exports; do
        $NM --defined-only "$BUILD/${p}_raw.o" | awk '$2 == "T" || $2 == "W" { print $3 }' | grep -x "$name_" > /dev/null ||
            { echo "${p}_all.o: no function '$name_'"; exit 1; }
        renames+=(--redefine-sym "$name_=${p}_$name_")
        echo "  $name_ -> ${p}_$name_"
    done
    $OBJCOPY "${renames[@]}" "$BUILD/${p}_raw.o" "$BUILD/${p}_renamed.o"
    $NM --defined-only "$BUILD/${p}_renamed.o" | awk -v p="${p}_" '($2 ~ /^[TDBRGS]$/ || ($2 ~ /^[WV]$/ && $3 !~ /^(_Z|DW.|__)/)) && index($3, p) != 1 { print $3 }' > "$BUILD/${p}_local.txt"
    $OBJCOPY --localize-symbols="$BUILD/${p}_local.txt" "$BUILD/${p}_renamed.o" "$BUILD/${p}_all.o"
    rm -f "$BUILD/${p}_raw.o" "$BUILD/${p}_renamed.o" "$BUILD/${p}_survey.o" "$BUILD/${p}_setting_"*.o
    echo "  $(wc -l < "$BUILD/${p}_local.txt") names made local; $($NM -u "$BUILD/${p}_all.o" | wc -l) taken from MP3's program"
    $SIZE "$BUILD/${p}_all.o"
}
guest $MP2 MarioParty2Recompiled mp2 MP2 \
    "func_80096C10_97810 func_80096708_97308 func_80096188_96D88 func_80079464_7A064 func_80011128_11D28 func_80079868_7A468 recomp_prc_reset"
guest $MP1 MarioPartyRecompiled mp1 MP1 "func_8007FAC0 func_8007F54C func_80060198 func_8006073C recomp_prc_reset"
[ "$STAGE" = guests ] && exit 0

step "MP3 with MP2 and MP1"
dup=$( { grep -ohE '[A-Za-z_][A-Za-z_0-9]* *= *0x8F[0-9A-Fa-f]+' mp3-patches/*.c $MP3/patches/syms.ld || true; } |
    tr -d ' ' | sort -u | awk -F= '{ a = toupper($2); n[a] = n[a] " " $1; c[a]++ } END { for (a in c) if (c[a] > 1) print a ":" n[a] }')
[ -z "$dup" ] || { echo "natives at one address (give one of each another):"; echo "$dup"; exit 1; }
if [ ! -f "$BUILD/mp3/build.ninja" ]; then
    cmake -S $MP3 -B "$BUILD/mp3" "${switch_args[@]}" -DCMAKE_PROJECT_MarioParty3Recompiled_INCLUDE="$ROOT/cmake/inject.cmake" \
        -DCOMBINED_MP2_OBJECT="$BUILD/mp2_all.o" -DCOMBINED_MP1_OBJECT="$BUILD/mp1_all.o" \
        -DCOMBINED_HOOKS="$(sort -u build/combined_hooks.txt | paste -sd';')" \
        -DNX_APP_ID=starrolltrilogy "-DNX_APP_NAME=Star Roll Trilogy" -DNX_UPDATE_REPO=Yirr777/StarRollTrilogy-NX \
        > "$BUILD/mp3-cmake.log" 2>&1 || { tail -20 "$BUILD/mp3-cmake.log"; exit 1; }
fi
cmake --build "$BUILD/mp3" --target MarioParty3Recompiled_nro -- -k 0
ls -la "$BUILD"/mp3/*.nro
