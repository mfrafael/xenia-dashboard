// Dashboard looks - Reads the original dashboard's XUI scenes (XUR version 5).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Blades draws the Xbox 360 dashboard 2.0.6717 from its own scene files:
// an element tree (figures, groups, text, controls that name a visual), the
// curves of every figure, named frames and keyframed timelines. The format,
// as XUIHelper reads it, with what this dashboard's files taught:
//
//   - "XUIB", version 5; when flags & 1 a block of ten counts (40 bytes)
//     sits between the header and the section table;
//   - strings (STRN) are indexed from 1; 0 is the empty string;
//   - an element's properties come class by class, the base class first,
//     each as a packed byte (low 3 bits: how many mask bytes follow) and its
//     masks in reverse order, 8 properties per mask; a class with no
//     properties set still takes its byte;
//   - a timeline names its property by the class's place counted from the
//     element's own class (derived first);
//   - a figure's points (CUST) are found by byte offset, or by index.
//
// Every read is checked against the end of its data: a cut or damaged file
// returns false with the reason, never reads past it.

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace hui::xui
{

struct Figure
{
    float box_w = 0.0f;
    float box_h = 0.0f;
    // The anchor, then the two controls of the curve that leaves it for
    // the next point (x, y each).
    std::vector<std::array<float, 6>> points;
};

struct Argb
{
    std::uint8_t r = 0, g = 0, b = 0, a = 0;
};

// A figure by its place in Document::figures (an index survives copies).
struct FigureRef
{
    int index = -1;
};

struct Props;
struct Value;
using List = std::vector<Value>;

struct Value
{
    std::variant<std::monostate, bool, std::int32_t, std::uint32_t, float, std::string,
                 std::array<float, 3>, std::array<float, 4>, Argb, FigureRef,
                 std::shared_ptr<Props>, std::shared_ptr<List>>
        v;

    const bool *boolean() const
    {
        return std::get_if<bool>(&v);
    }
    const std::int32_t *integer() const
    {
        return std::get_if<std::int32_t>(&v);
    }
    const std::uint32_t *unsigned_() const
    {
        return std::get_if<std::uint32_t>(&v);
    }
    const float *floating() const
    {
        return std::get_if<float>(&v);
    }
    const std::string *string() const
    {
        return std::get_if<std::string>(&v);
    }
    const std::array<float, 3> *vector() const
    {
        return std::get_if<std::array<float, 3>>(&v);
    }
    const std::array<float, 4> *quaternion() const
    {
        return std::get_if<std::array<float, 4>>(&v);
    }
    const Argb *color() const
    {
        return std::get_if<Argb>(&v);
    }
    const FigureRef *figure() const
    {
        return std::get_if<FigureRef>(&v);
    }
    const Props *object() const;
    const List *list() const;
};

struct Props
{
    std::vector<std::pair<std::string, Value>> items;

    const Value *find(std::string_view name) const;
    // Replaces the value, or adds it.
    void set(std::string_view name, Value value);
};

struct NamedFrame
{
    std::string name;
    int frame = 0;
    int command = 0;
    std::string target;
};

struct Key
{
    int frame = 0;
    int interpolation = 0; // 0 linear, 1 hold, 2 eased (by the three bytes below)
    int ease_in = 0;
    int ease_out = 0;
    int ease_scale = 0;
    std::vector<Value> values; // one per Timeline::paths entry
};

struct Timeline
{
    std::string target; // the Id of a child of the element that owns it
    // Dotted property paths ("Position", "Fill.FillColor"); an indexed
    // property's element as "Fill.Gradient.StopColor[2]".
    std::vector<std::string> paths;
    std::vector<Key> keys;
};

struct Element
{
    std::string cls;
    Props props;
    std::vector<Element> children;
    std::vector<NamedFrame> frames;
    std::vector<Timeline> timelines;

    std::string_view id() const;
};

struct Document
{
    Element root;
    std::vector<Figure> figures;
    std::vector<std::string> unknown_classes;
};

bool read_xur(std::string_view bytes, Document *out, std::string *error);

} // namespace hui::xui
