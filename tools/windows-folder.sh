#!/usr/bin/env bash
# Xenia Dashboard - Puts the Windows app together: build/windows/app, the folder
# the installer and the portable .exe are made of (after build-windows.sh).
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: WIN_TOOLS=<folder> tools/windows-folder.sh
# The folder also holds Node's Windows ZIP, unpacked as it came, and
# cacert.pem (https://curl.se/ca/cacert.pem) and 7za.exe (7-Zip).
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
tools=${WIN_TOOLS:?where SDL3, curl and Node are}
dir="$root/build/windows/app"
rm -rf "$dir"
mkdir -p "$dir/core" "$dir/node"
cp "$root/build/windows/xenia-dashboard.exe" "$dir/"
cp "$tools"/SDL3-*/x86_64-w64-mingw32/bin/SDL3.dll "$tools"/curl-*-win64-mingw/bin/libcurl-x64.dll "$dir/"
cp -r "$root/assets" "$dir/"
rm -rf "$dir/assets/windows" # inside the .exe already
find "$root/core" -maxdepth 1 -type f ! -name '*.test.js' -exec cp {} "$dir/core/" \;
cp "$tools"/node-*-win-x64/node.exe "$tools"/node-*-win-x64/LICENSE "$dir/node/"
cp "$tools"/cacert.pem "$tools"/7za.exe "$dir/"
cp "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.md" "$root/VERSION" "$dir/"
