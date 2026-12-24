#!/usr/bin/env bash
# Xenia Dashboard - Runs the desktop app (build it first: make app). Also the
# AppImage's AppRun.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
# The 1.x updater, installing as the 1.x closes, runs the new file and waits.
[[ -z ${APPIMAGE_EXIT_AFTER_INSTALL:-} ]] || exit 0
root=$(cd -- "$(dirname -- "$(readlink -f -- "${BASH_SOURCE[0]}")")" && pwd)
data="${XDG_DATA_HOME:-$HOME/.local/share}/xenia-dashboard-2"
# Portable: an AppImage with a "Xenia Dashboard Data" folder beside it, as the
# 1.x had. The 1.x's files there are brought over, and its Xenia builds used.
old=()
if [[ -n ${APPIMAGE:-} && -d $(dirname -- "$APPIMAGE")/"Xenia Dashboard Data" ]]; then
    old=("$(dirname -- "$APPIMAGE")/Xenia Dashboard Data")
    data="${old[0]}/2.0"
    export XD2_XENIA_DIR="${old[0]}/xenia"
fi
mkdir -p "$data"
# The games, looked for again each time (the 1.x library is brought over once).
# When that fails the last list is kept.
node=${XD2_NODE:-}
[[ -n $node || ! -x $root/node/bin/node ]] || node=$root/node/bin/node
[[ -n $node ]] || node=$(command -v node || echo "$HOME/.local/opt/node/bin/node")
export XD2_NODE="$node"
"$node" "$root/core/library.js" "$data" "${old[@]}" >"$data/games.log" 2>&1 || true
[[ -f $data/games.tsv ]] || : >"$data/games.tsv"
# Settings' pictures of the dashboards, drawn once with the player's covers.
if [[ -z ${HUI_SCRIPT:-} && ! -f $data/previews/metro.png && -s $data/games.tsv ]]; then
    "$root/tools/previews.sh" "$data/games.tsv" "$data/previews" >"$data/previews.log" 2>&1 &
fi
exec "$root/build/app/xenia_dashboard" "$root/assets" "$data" "$data/games.tsv" \
    "$root/core/launch.js" >"$data/log.txt" 2>&1
