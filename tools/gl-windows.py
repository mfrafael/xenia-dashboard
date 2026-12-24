#!/usr/bin/env python3
# Xenia Dashboard - Writes host/desktop/gl_windows.cpp: the OpenGL calls past
# 1.1, which opengl32.dll does not have, fetched from the driver.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: gl-windows.py <glcorearb.h> <function> ...
# A new call shows up as an undefined symbol when the Windows build links: run
# again with every name in the file's list and the new one.
import os
import re
import sys

header = open(sys.argv[1], encoding="utf-8").read()
bodies = []
for name in sorted(set(sys.argv[2:])):
    found = re.search(r"GLAPI ([^;]*?)APIENTRY %s \(([^;]*)\);" % name, header)
    if not found:
        sys.exit("not in the header: " + name)
    returns, given = found.group(1).strip(), found.group(2).strip()
    names = [] if given == "void" else [re.search(r"(\w+)(?:\[\d*\])?$", p.strip()).group(1)
                                        for p in given.split(",")]
    kept = "" if returns == "void" else "return "
    none = "" if returns == "void" else " {}"
    bodies.append(
        "%s APIENTRY %s(%s)\n{\n"
        "    static PFN%sPROC call = nullptr;\n"
        "    if (call == nullptr)\n"
        "        call = reinterpret_cast<PFN%sPROC>(SDL_GL_GetProcAddress(\"%s\"));\n"
        "    // None with no context: the objects freed as the app closes went with it.\n"
        "    if (call == nullptr)\n"
        "        return%s;\n"
        "    %scall(%s);\n}\n" % (returns, name, given, name.upper(), name.upper(), name, none, kept,
                                 ", ".join(names)))
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "host", "desktop", "gl_windows.cpp")
with open(out, "w", encoding="utf-8") as file:
    file.write("""// Xenia Dashboard - The OpenGL calls past 1.1, on Windows. Written by
// tools/gl-windows.py; do not edit.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef _WIN32

#include <GL/glcorearb.h>
#include <SDL3/SDL_video.h>

extern "C"
{

""" + "\n".join(bodies) + """
} // extern "C"

#endif
""")
print(len(bodies), "calls")
