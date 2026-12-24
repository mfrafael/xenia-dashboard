// Dashboard looks - The dashboard's main scene, placed on screen at a given frame.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/painter.hpp" // tessellate
#include "xui/scene.hpp"

#include "core/save_file.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace hui::xui
{

Transform2D Transform2D::then(const Transform2D &n) const
{
    Transform2D r;
    r.a = n.a * a + n.c * b;
    r.b = n.b * a + n.d * b;
    r.c = n.a * c + n.c * d;
    r.d = n.b * c + n.d * d;
    r.tx = n.a * tx + n.c * ty + n.tx;
    r.ty = n.b * tx + n.d * ty + n.ty;
    return r;
}

std::array<float, 2> Transform2D::apply(float x, float y) const
{
    return {a * x + c * y + tx, b * x + d * y + ty};
}

namespace
{

std::array<float, 3> vec(const Props &p, const char *name, std::array<float, 3> fallback)
{
    const Value *v = p.find(name);
    return v && v->vector() ? *v->vector() : fallback;
}

float num(const Props &p, const char *name, float fallback)
{
    const Value *v = p.find(name);
    return v && v->floating() ? *v->floating() : fallback;
}

Transform2D translate(float x, float y)
{
    Transform2D t;
    t.tx = x;
    t.ty = y;
    return t;
}

// The value of a timeline at frame: the last key at or before it, eased
// linearly towards the next unless that key holds; before the first key,
// the first key's value.
std::vector<Value> timeline_values(const Timeline &t, int frame)
{
    if (t.keys.empty())
        return {};
    const Key *before = &t.keys.front();
    const Key *after = nullptr;
    for (const Key &k : t.keys)
    {
        if (k.frame <= frame)
        {
            before = &k;
        }
        else
        {
            after = &k;
            break;
        }
    }
    if (!after || before->frame > frame || before->interpolation == 1)
        return before->values;
    const float span = static_cast<float>(after->frame - before->frame);
    const float t01 = span > 0.0f ? static_cast<float>(frame - before->frame) / span : 0.0f;
    std::vector<Value> out;
    out.reserve(before->values.size());
    for (std::size_t i = 0; i < before->values.size() && i < after->values.size(); ++i)
        out.push_back(interpolate(before->values[i], after->values[i], t01));
    return out;
}

// A child's properties with its parent's timelines applied at frame (each
// looping at its last key when loop is set; none before frame 0).
Props at_frame(const Element &parent, const Element &child, Props props, int frame, bool loop)
{
    if (frame < 0)
        return props;
    for (const Timeline &t : parent.timelines)
    {
        if (t.target != child.id())
            continue;
        const int last = t.keys.empty() ? 0 : t.keys.back().frame;
        const std::vector<Value> values =
            timeline_values(t, loop && last > 0 ? frame % last : frame);
        for (std::size_t i = 0; i < t.paths.size() && i < values.size(); ++i)
            set_path(props, t.paths[i], values[i]);
    }
    return props;
}

// An anchored child of a visual drawn at a control's size, or of a group
// that changed size: dw, dh is how much larger than in the file.
Props anchored(const Props &props, float dw, float dh)
{
    const Value *anchor = props.find("Anchor");
    const std::uint32_t a = anchor && anchor->unsigned_() ? *anchor->unsigned_() : 0;
    if (a == 0 || (dw == 0.0f && dh == 0.0f))
        return props;
    Props out = props;
    std::array<float, 3> pos = vec(props, "Position", {0, 0, 0});
    if ((a & 1) && (a & 4))
        out.set("Width", Value{num(props, "Width", 60.0f) + dw});
    else if (a & 4)
        pos[0] += dw;
    if ((a & 2) && (a & 8))
        out.set("Height", Value{num(props, "Height", 30.0f) + dh});
    else if (a & 8)
        pos[1] += dh;
    out.set("Position", Value{pos});
    return out;
}

} // namespace

Transform2D local_transform(const Props &p)
{
    const std::array<float, 3> pos = vec(p, "Position", {0, 0, 0});
    const std::array<float, 3> scale = vec(p, "Scale", {1, 1, 1});
    const std::array<float, 3> pivot = vec(p, "Pivot", {0, 0, 0});
    float angle = 0.0f;
    if (const Value *r = p.find("Rotation"); r && r->quaternion())
    {
        // Only the turn about z, for now: the dashboard's few tilted
        // elements (x, y set) are calibrated against the video later.
        const auto &q = *r->quaternion();
        angle = std::atan2(2.0f * (q[3] * q[2] + q[0] * q[1]),
                           1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]));
    }
    Transform2D s;
    s.a = scale[0];
    s.d = scale[1];
    Transform2D r;
    r.a = std::cos(angle);
    r.b = std::sin(angle);
    r.c = -r.b;
    r.d = r.a;
    return translate(-pivot[0], -pivot[1])
        .then(s)
        .then(r)
        .then(translate(pivot[0] + pos[0], pivot[1] + pos[1]));
}

Value interpolate(const Value &a, const Value &b, float t)
{
    if (const float *x = a.floating(); x && b.floating())
        return Value{*x + (*b.floating() - *x) * t};
    if (const auto *x = a.vector(); x && b.vector())
    {
        std::array<float, 3> out{};
        for (int i = 0; i < 3; ++i)
            out[i] = (*x)[i] + ((*b.vector())[i] - (*x)[i]) * t;
        return Value{out};
    }
    if (const auto *x = a.quaternion(); x && b.quaternion())
    {
        std::array<float, 4> out{};
        for (int i = 0; i < 4; ++i)
            out[i] = (*x)[i] + ((*b.quaternion())[i] - (*x)[i]) * t;
        return Value{out};
    }
    if (const Argb *x = a.color(); x && b.color())
    {
        const auto mix = [t](std::uint8_t u, std::uint8_t v)
        { return static_cast<std::uint8_t>(std::lround(u + (v - u) * t)); };
        const Argb &y = *b.color();
        return Value{Argb{mix(x->r, y.r), mix(x->g, y.g), mix(x->b, y.b), mix(x->a, y.a)}};
    }
    return a;
}

void set_path(Props &props, std::string_view path, const Value &value)
{
    const std::size_t dot = path.find('.');
    if (dot == std::string_view::npos)
    {
        const std::size_t bracket = path.find('[');
        if (bracket == std::string_view::npos)
        {
            props.set(path, value);
            return;
        }
        const std::string_view name = path.substr(0, bracket);
        const int index = std::atoi(std::string(path.substr(bracket + 1)).c_str());
        const Value *old = props.find(name);
        auto list = std::make_shared<List>(old && old->list() ? *old->list() : List{});
        if (index < 0 || index > 64)
            return;
        if (list->size() <= static_cast<std::size_t>(index))
            list->resize(static_cast<std::size_t>(index) + 1);
        (*list)[static_cast<std::size_t>(index)] = value;
        props.set(name, Value{list});
        return;
    }
    const std::string_view head = path.substr(0, dot);
    const Value *old = props.find(head);
    auto inner = std::make_shared<Props>(old && old->object() ? *old->object() : Props{});
    set_path(*inner, path.substr(dot + 1), value);
    props.set(head, Value{inner});
}

bool Scene::load(const std::string &dir, std::string *error)
{
    loaded_ = false;
    visuals_.clear();
    const struct
    {
        const char *name;
        Document *doc;
    } files[] = {{"dashmain.xur", &main_}, {"skin.xur", &skin_}};
    for (const auto &f : files)
    {
        std::string data;
        if (!save::read_file(dir + "/" + f.name, &data))
        {
            *error = std::string("cannot read ") + f.name;
            return false;
        }
        std::string why;
        if (!read_xur(data, f.doc, &why))
        {
            *error = std::string(f.name) + ": " + why;
            return false;
        }
    }
    collect_visuals();
    loaded_ = true;
    return true;
}

bool Scene::load_skin(const std::string &file, const std::vector<std::string_view> &keep,
                      std::string *error)
{
    loaded_ = false;
    visuals_.clear();
    main_ = {};
    skin_ = {};
    std::string data;
    if (!save::read_file(file, &data))
    {
        *error = "cannot read " + file;
        return false;
    }
    Document all;
    if (!read_xur(data, &all, error))
        return false;
    std::vector<Element *> stack{&all.root};
    while (!stack.empty())
    {
        Element *e = stack.back();
        stack.pop_back();
        if (e->cls == "XuiVisual" && std::find(keep.begin(), keep.end(), e->id()) != keep.end())
        {
            skin_.root.children.push_back(std::move(*e));
            continue;
        }
        for (Element &c : e->children)
            stack.push_back(&c);
    }
    skin_.figures = std::move(all.figures);
    collect_visuals();
    loaded_ = true;
    return true;
}

void Scene::collect_visuals()
{
    std::vector<const Element *> stack{&skin_.root};
    while (!stack.empty())
    {
        const Element *e = stack.back();
        stack.pop_back();
        if (e->cls == "XuiVisual" && !e->id().empty())
            visuals_.emplace(std::string(e->id()), Visual{e, &skin_});
        for (const Element &c : e->children)
            stack.push_back(&c);
    }
}

int Scene::frame_of(std::string_view named) const
{
    if (!loaded_)
        return -1;
    std::vector<const Element *> stack{&main_.root};
    while (!stack.empty())
    {
        const Element *e = stack.back();
        stack.pop_back();
        for (const NamedFrame &f : e->frames)
        {
            if (f.name == named)
                return f.frame;
        }
        for (const Element &c : e->children)
            stack.push_back(&c);
    }
    return -1;
}

std::vector<std::string> Scene::sounds_between(int from, int to) const
{
    std::vector<std::pair<int, std::string>> found;
    if (!loaded_)
        return {};
    std::vector<const Element *> stack{&main_.root};
    while (!stack.empty())
    {
        const Element *e = stack.back();
        stack.pop_back();
        for (const Timeline &t : e->timelines)
        {
            const Element *target = nullptr;
            for (const Element &c : e->children)
            {
                if (c.id() == t.target)
                    target = &c;
            }
            if (!target || target->cls != "XuiSoundXAudio")
                continue;
            for (std::size_t p = 0; p < t.paths.size(); ++p)
            {
                if (t.paths[p] != "File")
                    continue;
                for (const Key &k : t.keys)
                {
                    const std::string *file =
                        p < k.values.size() ? std::get_if<std::string>(&k.values[p].v) : nullptr;
                    if (k.frame >= from && k.frame < to && file && !file->empty())
                        found.emplace_back(k.frame, *file);
                }
            }
        }
        for (const Element &c : e->children)
            stack.push_back(&c);
    }
    std::stable_sort(found.begin(), found.end(),
                     [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<std::string> out;
    for (auto &f : found)
        out.push_back(std::move(f.second));
    return out;
}

namespace
{

// The least and greatest x of a figure's points on screen.
std::array<float, 2> span(const Placed &p)
{
    const auto size = [&](const char *name)
    {
        const Value *v = p.props.find(name);
        return v && v->floating() ? *v->floating() : 0.0f;
    };
    const Mesh mesh = tessellate(*p.figure, size("Width"), size("Height"), true);
    std::array<float, 2> out{1e9f, -1e9f};
    for (std::size_t i = 0; i + 1 < mesh.xy.size(); i += 2)
    {
        const float x = p.point(mesh.xy[i], mesh.xy[i + 1])[0];
        out = {std::min(out[0], x), std::max(out[1], x)};
    }
    return out;
}

// The shading under a page's header and over its footer (Panel_shadow) is a
// middle, a left end and a right end that let through. The files leave the
// middle a fraction of a unit over one end or short of it, a line of one pixel:
// it is stretched to reach exactly from one end to the other.
void join_page_shading(std::vector<Placed> *placed)
{
    for (std::size_t i = 0; i + 3 < placed->size(); ++i)
    {
        Placed *piece = placed->data() + i;
        if (std::string_view(piece[0].element->id()).rfind("Panel_shadow", 0) != 0 ||
            !piece[1].figure || !piece[2].figure || !piece[3].figure)
            continue;
        const auto middle = span(piece[1]);
        const float left = span(piece[2])[1];
        const float right = span(piece[3])[0];
        if (middle[1] <= middle[0])
            continue;
        const float by = (right - left) / (middle[1] - middle[0]);
        Transform2D &t = piece[1].to_screen;
        t.a *= by;
        t.c *= by;
        t.tx = left + (t.tx - middle[0]) * by;
    }
}

} // namespace

std::vector<Placed> Scene::flatten(int frame, const Overrides &overrides, int visual_frame) const
{
    std::vector<Placed> out;
    if (loaded_)
        place(main_.root, main_, main_.root.props, Transform2D{}, 1.0f, 0, frame, visual_frame,
              false, overrides, &out);
    join_page_shading(&out);
    return out;
}

std::array<float, 2> Placed::point(float x, float y) const
{
    constexpr float kNear = 0.35f;
    std::array<float, 2> at = to_screen.apply(x, y);
    if (join != 0.0f && std::fabs(at[1] - join) < kNear)
        at[1] = join;
    return at;
}

std::vector<Placed> Scene::flatten_visual(std::string_view visual, float width, float height,
                                          int frame, const Overrides &overrides) const
{
    std::vector<Placed> out;
    const auto it = visuals_.find(std::string(visual));
    if (it != visuals_.end())
        hold(it->second, width, height, Transform2D{}, 1.0f, 0, frame, false, overrides, &out);
    // The list's side shadow ends about a fifth of a unit above its end
    // piece, a line of one pixel on a large screen. Both let through, so
    // they may not overlap either: their edges become the same.
    constexpr float kPieceEdge = 10.0f; // from the end piece's foot up to it
    for (const Placed &end : out)
    {
        if (end.element->id() != "side_shadow_topEndPiece")
            continue;
        const float join = end.to_screen.ty - kPieceEdge;
        for (Placed &p : out)
        {
            if (p.element->id() == "side_shadow_top" || &p == &end)
                p.join = join;
        }
        break;
    }
    return out;
}

int Scene::frame_in(std::string_view visual, std::string_view named) const
{
    const auto it = visuals_.find(std::string(visual));
    if (it == visuals_.end())
        return -1;
    for (const NamedFrame &f : it->second.element->frames)
    {
        if (f.name == named)
            return f.frame;
    }
    return -1;
}

float Scene::shown(std::string_view id, int frame) const
{
    if (!loaded_)
        return 0.0f;
    for (const Element &scene : main_.root.children)
    {
        for (const Element &c : scene.children)
        {
            if (c.id() != id)
                continue;
            const Props props = at_frame(scene, c, c.props, frame, false);
            const Value *show = props.find("Show");
            const bool hidden = show && show->boolean() && !*show->boolean();
            return hidden ? 0.0f : num(props, "Opacity", 1.0f);
        }
    }
    return 0.0f;
}

void Scene::place(const Element &e, const Document &doc, Props props, const Transform2D &parent,
                  float opacity, int blend, int frame, int visual_frame, bool loop,
                  const Overrides &overrides, std::vector<Placed> *out) const
{
    for (const std::string &id : overrides.hidden)
    {
        if (e.id() == id)
            return;
    }
    for (const auto &[id, visual] : overrides.visual_of)
    {
        if (e.id() == id)
            props.set("Visual", Value{visual});
    }
    const Value *visual_name = props.find("Visual");
    std::string visual = visual_name && visual_name->string() ? *visual_name->string() : "";
    for (const auto &[from, to] : overrides.rename)
    {
        if (visual == from)
        {
            visual = to;
            break;
        }
    }
    const Visual *shown = nullptr;
    if (const auto it = visuals_.find(visual); !visual.empty() && it != visuals_.end())
        shown = &it->second;
    if (const Value *show = props.find("Show"); show && show->boolean() && !*show->boolean())
        return;
    Placed p;
    p.element = &e;
    p.to_screen = local_transform(props).then(parent);
    p.opacity = opacity * num(props, "Opacity", 1.0f);
    for (const auto &[id, factor] : overrides.fade)
    {
        if (e.id() == id)
            p.opacity *= factor;
    }
    const Value *mode = props.find("BlendMode");
    // 0 and 1 both keep the parent's mode (the jewel's shimmer says 1
    // inside a group that subtracts).
    p.blend = mode && mode->unsigned_() && *mode->unsigned_() > 1
                  ? static_cast<int>(*mode->unsigned_())
                  : blend;
    if (const Value *points = props.find("Points"); points && points->figure())
    {
        const int i = points->figure()->index;
        if (i >= 0 && static_cast<std::size_t>(i) < doc.figures.size())
            p.figure = &doc.figures[static_cast<std::size_t>(i)];
    }
    p.props = std::move(props);
    const Transform2D to_screen = p.to_screen;
    const float alpha = p.opacity;
    const int mode_here = p.blend;
    const Props &mine = p.props;
    const float width = num(mine, "Width", 60.0f);
    const float height = num(mine, "Height", 30.0f);
    out->push_back(std::move(p));

    if (shown)
    {
        // A visual with named frames shows states the program picks (Normal,
        // Press): drawn in its default one. One without plays by itself
        // (the swirl, the jewels' glow): at the visuals' clock, looping.
        const int clock = shown->element->frames.empty() ? visual_frame : -1;
        hold(*shown, width, height, to_screen, alpha, mode_here, clock, true, overrides, out);
    }

    // A group a timeline (or its own anchors) made larger than the file says
    // takes along what is anchored in it (the open page's glass bands).
    const float grown_w = width - num(e.props, "Width", 60.0f);
    const float grown_h = height - num(e.props, "Height", 30.0f);
    for (const Element &c : e.children)
        place(c, doc, at_frame(e, c, anchored(c.props, grown_w, grown_h), frame, loop), to_screen,
              alpha, mode_here, frame, visual_frame, loop, overrides, out);
}

void Scene::hold(const Visual &visual, float width, float height, const Transform2D &to_screen,
                 float opacity, int blend, int clock, bool loop, const Overrides &overrides,
                 std::vector<Placed> *out) const
{
    const Element &root = *visual.element;
    const float dw = width - num(root.props, "Width", 60.0f);
    const float dh = height - num(root.props, "Height", 30.0f);
    // The visual's root is a group inside the control: its Scale (the
    // skin draws the blades at 0.9) sizes what it holds, about the
    // control's corner, not the control's own pivot, and its Position
    // (the blades sit 25 down) moves it. Its size and anchors stay the
    // control's.
    Props inner;
    if (const Value *scale = root.props.find("Scale"))
        inner.set("Scale", *scale);
    if (const Value *position = root.props.find("Position"))
        inner.set("Position", *position);
    const Transform2D holds = local_transform(inner).then(to_screen);
    for (const Element &c : root.children)
        place(c, *visual.document, at_frame(root, c, anchored(c.props, dw, dh), clock, loop), holds,
              opacity, blend, clock, clock, loop, overrides, out);
}

} // namespace hui::xui
