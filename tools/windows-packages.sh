#!/usr/bin/env bash
# Xenia Dashboard - Makes the Windows installer, the portable .exe and the
# latest.yml the 1.x dashboard's updater reads, from build/windows/app (after
# windows-folder.sh).
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: tools/windows-packages.sh <out folder>
# MAKENSIS names NSIS's compiler; without it, the Windows one unpacked in
# WIN_TOOLS is run through Wine.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out=$(mkdir -p "${1:?usage: tools/windows-packages.sh <out folder>}" && cd "$1" && pwd)
version=$(<"$root/VERSION")
if [[ -n ${MAKENSIS:-} ]]; then
    nsis=("$MAKENSIS")
    path_for() { printf '%s' "$1"; }
else
    nsis=(wine "${WIN_TOOLS:?where NSIS is}"/nsis-*/makensis.exe)
    export WINEDEBUG=-all
    path_for() { winepath -w "$1"; }
fi
for kind in installer:Setup portable:Portable; do
    "${nsis[@]}" -V2 -DVERSION="$version" -DSOURCE="$(path_for "$root/build/windows/app")" \
        -DOUT="$(path_for "$out/Xenia-Dashboard-$version-${kind#*:}.exe")" \
        "$(path_for "$root/assets/windows/${kind%:*}.nsi")"
done
setup=Xenia-Dashboard-$version-Setup.exe
sha=$(openssl dgst -sha512 -binary "$out/$setup" | base64 -w0)
cat >"$out/latest.yml" <<YML
version: $version
files:
  - url: $setup
    sha512: $sha
    size: $(stat -c %s "$out/$setup")
path: $setup
sha512: $sha
releaseDate: '$(date -u +%Y-%m-%dT%H:%M:%S.000Z)'
YML
