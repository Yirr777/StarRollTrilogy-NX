#!/bin/bash
# Writes switch/patches/switch-<name>.patch from the submodules' working trees: what each holds beyond its commit and
# N64Recomp-browser's patch (the web's, which switch/build.sh applies first). Run it after changing a submodule for
# the Switch, then commit the patches; it also marks them applied (build/patch-stamps/), since the tree has them.
#   C:\msys64\usr\bin\bash.exe -l switch/export_patches.sh
set -e
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
OUT="$ROOT/switch/patches"
WEB=lib/N64Recomp-browser/patches
mkdir -p "$OUT" build/patch-stamps
export_one() { # <submodule> <web patch or ""> <name>
    local dir="$1" web="$2" name="$3" wt="$ROOT/build/tmp-wt/$3"
    rm -rf "$wt"; git -C "$dir" worktree prune
    # A worktree at the submodule's commit with the web's patch, committed there so the diff below leaves it out.
    git -c core.autocrlf=false -C "$dir" worktree add -q --detach "$wt" HEAD
    if [ -n "$web" ]; then
        git -C "$wt" apply --whitespace=nowarn "$ROOT/$web" || { echo "$web does not apply to $dir"; exit 1; }
    fi
    git -C "$wt" add -A
    git -C "$wt" -c user.name=export -c user.email=export@localhost -c commit.gpgsign=false \
        commit -q --allow-empty --no-verify -m web
    # The live tree's changed and new files on top (nested submodules are their own patches).
    git -C "$dir" status --porcelain --untracked-files=all | while IFS= read -r line; do
        f="${line:3}"
        [ -d "$dir/$f" ] && continue
        if [ -f "$dir/$f" ]; then mkdir -p "$wt/$(dirname "$f")"; cp "$dir/$f" "$wt/$f"; else rm -f "$wt/$f"; fi
    done
    git -C "$wt" add -A
    local patch="$OUT/switch-$name.patch"
    git -C "$wt" -c core.autocrlf=false diff --cached --binary > "$patch"
    git -C "$dir" worktree remove --force "$wt"
    if [ -s "$patch" ]; then
        sha1sum "$patch" | cut -d' ' -f1 > "build/patch-stamps/$(echo "$dir" | tr '/' '_')-switch-$name.patch"
        echo "switch-$name.patch: $(grep -c '^diff --git' "$patch") files"
    else
        rm -f "$patch"
    fi
}
export_one lib/rt64 $WEB/rt64.patch rt64
export_one lib/rt64/src/contrib/plume $WEB/plume.patch plume
export_one lib/N64ModernRuntime $WEB/N64ModernRuntime.patch N64ModernRuntime
export_one lib/N64ModernRuntime/N64Recomp $WEB/N64Recomp.patch N64Recomp
export_one lib/RecompFrontend $WEB/RecompFrontend.patch RecompFrontend
export_one lib/RecompFrontend/recompui/lib/RmlUi "" RmlUi
