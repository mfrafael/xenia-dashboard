#!/usr/bin/env bash
# Xenia Dashboard - Builds build/windows/xenia-dashboard.exe, the Windows app,
# on Linux.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: WIN_TOOLS=<folder> tools/build-windows.sh
# The folder holds llvm-mingw, SDL3's mingw package and curl's Windows one,
# each unpacked as it came.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
source "$root/tools/ninja-build.sh"
tools=${WIN_TOOLS:?where llvm-mingw, SDL3 and curl are}
llvm=("$tools"/llvm-mingw-*)
sdl=("$tools"/SDL3-*/x86_64-w64-mingw32)
curl=("$tools"/curl-*-win64-mingw)
cxx="${llvm[0]}/bin/x86_64-w64-mingw32-clang++"
cc="${llvm[0]}/bin/x86_64-w64-mingw32-clang"
build="$root/build/windows"
version=$(<"$root/VERSION")
include=(-isystem "$root/third_party" -isystem "${sdl[0]}/include" -isystem "${curl[0]}/include"
    -isystem "$tools/gl" -I"$root/src" -I"$root/host")
compat=(-include "$root/host/windows_compat.hpp")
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
        ninja_edge CC "$object" "$cc" -std=c11 -O2 -w -I"$root/src" \
            -MD -MF "$object.d" -c "$source" -o "$object"
    else
        ninja_inputs=("$source" "$cxx" "$root/VERSION")
        ninja_edge CXX "$object" "$cxx" -std=c++20 -O2 -Wall -Wextra \
            -DGL_GLEXT_PROTOTYPES=1 "-DXD_VERSION=\"$version\"" -DHUI_POINTER=1 -DHUI_DESKTOP=1 \
            "${include[@]}" "${compat[@]}" -MD -MF "$object.d" -c "$source" -o "$object"
    fi
    objects+=("$object")
done
# The icon, and the manifest that says UTF-8 and the screen's own pixels.
ninja_inputs=("$root/assets/windows/app.rc" "$root/assets/windows/app.manifest" "$root/assets/windows/icon.ico")
ninja_edge RC "$build/obj/app.res.o" "${llvm[0]}/bin/x86_64-w64-mingw32-windres" -I"$root" \
    "$root/assets/windows/app.rc" -o "$build/obj/app.res.o"
objects+=("$build/obj/app.res.o")
ninja_inputs=("${objects[@]}")
ninja_edge LINK "$build/xenia-dashboard.exe" "$cxx" "${objects[@]}" \
    "${sdl[0]}/lib/libSDL3.dll.a" "${curl[0]}/lib/libcurl.dll.a" -lopengl32 -static -lpthread -mwindows -Wl,--error-limit=0 \
    -o "$build/xenia-dashboard.exe"
ninja_run -k 0
