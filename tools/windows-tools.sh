#!/usr/bin/env bash
# Xenia Dashboard - Fetches what the Windows build takes from others into a
# folder, each at a fixed version and only when its SHA-256 matches.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: tools/windows-tools.sh <folder>      (then WIN_TOOLS=<folder>)
# Needs curl, tar, unzip, 7z, and the system's OpenGL headers.
set -euo pipefail
tools=$(mkdir -p "${1:?usage: tools/windows-tools.sh <folder>}" && cd "$1" && pwd)
mkdir -p "$tools/dl"
fetch() { # name sha256 url
    [[ -e $tools/dl/$1 ]] || curl -fsSL -o "$tools/dl/$1" "$3"
    echo "$2  $tools/dl/$1" | sha256sum --check --strict --quiet
}
llvm=llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64.tar.xz
fetch $llvm 7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be \
    https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$llvm
fetch sdl3.tar.gz ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0 \
    https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-mingw.tar.gz
fetch curl.zip 0dde57adcdb805c3eb0a1200d944527c19c16bddc84c5465ce3efdad7b4e4064 \
    https://curl.se/windows/dl-8.24.0_4/curl-8.24.0_4-win64-mingw.zip
fetch node.zip 2b0ff57b049cda1bbcea2240eec20467018713c1efe1f7360c2681859b90ed71 \
    https://nodejs.org/dist/v22.23.3/node-v22.23.3-win-x64.zip
fetch cacert.pem e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12 \
    https://curl.se/ca/cacert-2026-12-03.pem
fetch 7zip-extra.7z 396c180f12d2247c24b0b1fcd482c6fc2a2700f61211ffede1061dd971f5e104 \
    https://github.com/ip7z/7zip/releases/download/26.06/7z2606-extra.7z
tar -xf "$tools/dl/$llvm" -C "$tools"
tar -xf "$tools/dl/sdl3.tar.gz" -C "$tools"
unzip -qo "$tools/dl/curl.zip" -d "$tools"
unzip -qo "$tools/dl/node.zip" -d "$tools"
7z e -y -o"$tools" "$tools/dl/7zip-extra.7z" x64/7za.exe >/dev/null
cp "$tools/dl/cacert.pem" "$tools/cacert.pem"
# Only Khronos' headers, away from the system's own.
mkdir -p "$tools/gl/GL" "$tools/gl/KHR"
cp /usr/include/GL/glcorearb.h "$tools/gl/GL/"
cp /usr/include/KHR/khrplatform.h "$tools/gl/KHR/"
