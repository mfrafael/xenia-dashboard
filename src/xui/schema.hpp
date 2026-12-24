// Dashboard looks - The XUI v5 class tables the dashboard's scenes are written against.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A XUR file stores an element's properties as bit masks over its class's
// property table (and its base classes'), so reading one needs the tables.
// They come from XUIHelper's (tools/xui/gen-schema.py, schema_v5.inc).

#pragma once

#include <string_view>

namespace hui::xui
{

enum class PropType
{
    boolean,
    integer,
    unsigned_,
    string,
    floating,
    vector,
    quaternion,
    color,
    custom,
    object,
};

struct PropDef
{
    const char *name;
    PropType type;
    bool indexed;
    const char *object_class; // the class of an object property's value
};

struct ClassDef
{
    const char *name;
    const char *base; // "" for none
    const PropDef *props;
    int count;
};

// The class by name, or nullptr.
const ClassDef *find_class(std::string_view name);

} // namespace hui::xui
