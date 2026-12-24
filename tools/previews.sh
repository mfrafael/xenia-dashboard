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
        # An invented release date: the card shows one, and nothing is asked for.
        mkdir -p "$work/known/launchbox-art"
        printf '%d\tStudio\t\t%d-05-04\n' $((2005 + n % 8)) $((2005 + n % 8)) \
            >"$work/known/launchbox-art/$(printf '4E58%04d' "$n").txt"
    done < <(find "$root/tests/fixtures/showcase/homebrew" -name param.json -print0 | sort -z) >"$work/games.tsv"
fi
data=$work/known
if [[ $# -gt 0 ]]; then
    data=$(dirname -- "$1")
else
    mkdir -p "$data/launchbox"
    printf 2 >"$data/launchbox/art-version.txt"
fi
mkdir -p "$out"
i=0
for look in blades nxe kinect metro; do
    mkdir "$work/$look"
    # What is already known of the games, so that nothing is downloaded here.
    for known in launchbox launchbox-art; do
        [[ -d $data/$known ]] || continue
        mkdir "$work/$look/$known"
        find "$data/$known" -maxdepth 1 -type f \( -name '*.txt' -o -name index.tsv \) \
            -exec cp {} "$work/$look/$known/" \;
    done
    HUI_LOOK=$i SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy HUI_SCRIPT="200:shot,210:quit" \
        "$root/build/app/xenia_dashboard" "$root/assets" "$work/$look" "$work/games.tsv" /dev/null
    if command -v magick >/dev/null; then
        magick "$work/$look/shot-200.png" -resize 960x540 -strip "$out/$look.png"
    else
        cp "$work/$look/shot-200.png" "$out/$look.png"
    fi
    i=$((i + 1))
done
