#!/usr/bin/env bash
# Xenia Dashboard - Draws Settings' picture of each dashboard. Needs a built
# app (make app).
#   tools/previews.sh                     the pictures that ship (assets/previews),
#                                         with the invented games of the fixtures
#   tools/previews.sh <games.tsv> <dir>   the player's own, with their covers,
#                                         into a folder of theirs (app.sh)
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
out=${2:-$root/assets/previews}
if [[ $# -gt 0 ]]; then
    # Xbox 360 games with a cover: what the pictures show.
    awk -F '\t' '$3 != "" && $5 != "native"' "$1" >"$work/games.tsv"
    [[ -s $work/games.tsv ]] || exit 0
else
    n=0
    while IFS= read -r -d '' param; do
        folder=$(dirname -- "$param")
        name=$(sed -n 's/.*"titleName": *"\([^"]*\)".*/\1/p' "$param" | head -1)
        [[ $name == RetroArch || ! -f $folder/icon0.png ]] && continue
        n=$((n + 1))
        printf '4E58%04d\t%s\t%s\t%s\txbox\n' "$n" "$name" "$folder/icon0.png" "$folder/icon0.png"
    done < <(find "$root/tests/fixtures/showcase/homebrew" -name param.json -print0 | sort -z) >"$work/games.tsv"
fi
mkdir -p "$out"
i=0
for look in blades nxe kinect metro; do
    mkdir "$work/$look"
    HUI_LOOK=$i SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy HUI_SCRIPT="200:shot,210:quit" \
        "$root/build/app/xenia_dashboard" "$root/assets" "$work/$look" "$work/games.tsv" /dev/null
    if command -v magick >/dev/null; then
        magick "$work/$look/shot-200.png" -resize 960x540 -strip "$out/$look.png"
    else
        cp "$work/$look/shot-200.png" "$out/$look.png"
    fi
    i=$((i + 1))
done
