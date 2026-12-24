// Dashboard looks - The XUI v5 class tables the dashboard's scenes are written against.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/schema.hpp"

namespace hui::xui
{

namespace
{
#include "xui/schema_v5.inc"
} // namespace

const ClassDef *find_class(std::string_view name)
{
    for (const ClassDef &c : kClasses)
    {
        if (name == c.name)
            return &c;
    }
    return nullptr;
}

} // namespace hui::xui
