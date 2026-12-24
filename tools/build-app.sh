#!/usr/bin/env bash
# Xenia Dashboard - Builds build/xenia_dashboard, the desktop app.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
source "$root/tools/ninja-build.sh"
cxx=$(command -v "${HOST_CXX:-clang++}")
cc=$(command -v "${HOST_CC:-clang}")
build="$root/build/app"
version=$(<"$root/VERSION")
ninja_begin "$build/build.ninja"
sources=("$root/host/platform_host.cpp")
while IFS= read -r -d '' source; do
    sources+=("$source")
done < <(find "$root/host/desktop" "$root/src" -type f \( -name '*.cpp' -o -name '*.c' \) -print0 | sort -z)
objects=()
for source in "${sources[@]}"; do
    relative=${source#"$root/"}
    object="$build/obj/${relative//\//_}.o"
    if [[ $source == *.c ]]; then
        ninja_inputs=("$source" "$cc")
        ninja_edge CC "$object" "${compiler_cache[@]}" "$cc" -std=c11 -O2 -w -I"$root/src" \
            -MD -MF "$object.d" -c "$source" -o "$object"
    else
        ninja_inputs=("$source" "$cxx" "$root/VERSION")
        ninja_edge CXX "$object" "${compiler_cache[@]}" "$cxx" -std=c++20 -O2 -Wall -Wextra \
            -DGL_GLEXT_PROTOTYPES=1 "-DXD_VERSION=\"$version\"" -DHUI_POINTER=1 -DHUI_DESKTOP=1 -isystem "$root/third_party" -I"$root/src" -I"$root/host" \
            -MD -MF "$object.d" -c "$source" -o "$object"
    fi
    objects+=("$object")
done
ninja_inputs=("${objects[@]}")
# $ORIGIN: the AppImage carries SDL3 in lib/ (tools/appimage.sh).
ninja_edge LINK "$build/xenia_dashboard" "$cxx" "${objects[@]}" -lSDL3 -lOpenGL -lcurl -lm \
    -lpthread '-Wl,-rpath,$ORIGIN/../../lib' -o "$build/xenia_dashboard"
ninja_run
