#!/usr/bin/env bash
# Xenia Dashboard - Makes Xenia-Dashboard.AppImage and the latest-linux.yml the
# 1.x dashboard's updater reads. Needs a built app (make app).
#   tools/appimage.sh <out folder>
# NODE_BIN, SDL3_LIB and APPIMAGETOOL name what is taken from the machine.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out=${1:?usage: tools/appimage.sh <out folder>}
binary=${XD2_BINARY:-$root/build/app/xenia_dashboard}
node=${NODE_BIN:-$(command -v node)}
sdl=${SDL3_LIB:-$(ldconfig -p | awk '$1 == "libSDL3.so.0" { print $NF; exit }')}
version=$(<"$root/VERSION")
# The library goes to every distribution, so it may ask by name for the C
# library only: SDL built from source opens audio and video as it finds them.
extra=$(readelf -d "$sdl" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\].*/\1/p' |
    grep -vE '^(libc|libm|libdl|libpthread|librt)\.so|^ld-linux' | tr '\n' ' ' || true)
[[ -z $extra ]] || { echo "$sdl needs $extra: not every system has them" >&2; exit 3; }
dir=$out/AppDir
mkdir -p "$out"
[[ -e $dir ]] && { echo "$dir is already there; take it away first" >&2; exit 2; }
mkdir -p "$dir/build/app" "$dir/core" "$dir/host/desktop" "$dir/tools" "$dir/node/bin" "$dir/lib"
cp "$root/app.sh" "$root/VERSION" "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.md" "$dir/"
cp "$binary" "$dir/build/app/xenia_dashboard"
find "$root/core" -maxdepth 1 -type f ! -name '*.test.js' -exec cp {} "$dir/core/" \;
cp -r "$root/assets" "$dir/"
cp "$root/tools/previews.sh" "$dir/tools/"
cp -L "$node" "$dir/node/bin/node"
cp -L "$sdl" "$dir/lib/libSDL3.so.0"
ln -s app.sh "$dir/AppRun"
cp "$root/assets/icon.png" "$dir/xenia-dashboard.png"
cat >"$dir/xenia-dashboard.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Xenia Dashboard
Exec=AppRun
Icon=xenia-dashboard
Categories=Game;
DESKTOP
chmod +x "$dir/app.sh" "$dir/tools/previews.sh" "$dir/build/app/xenia_dashboard" "$dir/node/bin/node"
[[ -z ${XD2_APPDIR_ONLY:-} ]] || exit 0

file=$out/Xenia-Dashboard.AppImage
ARCH=x86_64 "${APPIMAGETOOL:-appimagetool}" "$dir" "$file"
sha=$(openssl dgst -sha512 -binary "$file" | base64 -w0)
size=$(stat -c %s "$file")
cat >"$out/latest-linux.yml" <<YML
version: $version
files:
  - url: Xenia-Dashboard.AppImage
    sha512: $sha
    size: $size
path: Xenia-Dashboard.AppImage
sha512: $sha
releaseDate: '$(date -u +%Y-%m-%dT%H:%M:%S.000Z)'
YML
