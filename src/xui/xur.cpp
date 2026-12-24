// Dashboard looks - Reads the original dashboard's XUI scenes (XUR version 5).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/xur.hpp"

#include "xui/schema.hpp"

#include <cstring>
#include <unordered_map>

namespace hui::xui
{

const Props *Value::object() const
{
    const auto *p = std::get_if<std::shared_ptr<Props>>(&v);
    return p ? p->get() : nullptr;
}

const List *Value::list() const
{
    const auto *p = std::get_if<std::shared_ptr<List>>(&v);
    return p ? p->get() : nullptr;
}

const Value *Props::find(std::string_view name) const
{
    for (const auto &[key, value] : items)
    {
        if (key == name)
            return &value;
    }
    return nullptr;
}

void Props::set(std::string_view name, Value value)
{
    for (auto &[key, old] : items)
    {
        if (key == name)
        {
            old = std::move(value);
            return;
        }
    }
    items.emplace_back(std::string(name), std::move(value));
}

std::string_view Element::id() const
{
    const Value *v = props.find("Id");
    return v && v->string() ? std::string_view(*v->string()) : std::string_view();
}

namespace
{

// Deep enough for the dashboard's scenes (about 10 levels); a damaged file
// cannot recurse without end.
constexpr int kMaxDepth = 64;

class Reader
{
  public:
    Reader(std::string_view data, Document *doc, std::string *error)
        : d_(data), doc_(doc), error_(error), end_(data.size())
    {
    }

    bool run()
    {
        if (d_.size() < 20 || d_.substr(0, 4) != "XUIB")
            return fail("bad magic: not a XUR file");
        p_ = 4;
        const std::uint32_t version = u32();
        const std::uint32_t flags = u32();
        i16(); // the tool's version
        u32(); // file size
        const int count = i16();
        if (version != 5)
            return fail("not version 5");
        p_ = 20 + ((flags & 1) ? 40 : 0);
        for (int i = 0; i < count && ok_; ++i)
        {
            const std::string_view name = bytes(4);
            const std::uint32_t off = u32();
            const std::uint32_t len = u32();
            if (!ok_)
                break;
            if (off > d_.size() || len > d_.size() - off)
                return fail("section beyond the end of the file");
            sections_[std::string(name)] = {off, len};
        }
        if (!ok_)
            return false;
        if (!read_strings() || !read_floats("VECT", &vects_) || !read_floats("QUAT", &quats_) ||
            !read_figures())
            return false;
        const auto data = sections_.find("DATA");
        if (data == sections_.end())
            return fail("no DATA section");
        p_ = data->second.first;
        end_ = data->second.first + data->second.second;
        doc_->root = read_element(nullptr, 0);
        return ok_;
    }

  private:
    using Section = std::pair<std::size_t, std::size_t>;

    bool fail(const std::string &why)
    {
        if (ok_ && error_)
            *error_ = why;
        ok_ = false;
        return false;
    }

    bool need(std::size_t n)
    {
        if (!ok_)
            return false;
        if (n > end_ - p_ || p_ > end_)
            return fail("unexpected end of data");
        return true;
    }

    std::string_view bytes(std::size_t n)
    {
        if (!need(n))
            return {};
        const std::string_view out = d_.substr(p_, n);
        p_ += n;
        return out;
    }

    std::uint8_t u8()
    {
        if (!need(1))
            return 0;
        return static_cast<std::uint8_t>(d_[p_++]);
    }

    std::uint32_t u32()
    {
        if (!need(4))
            return 0;
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
            v = (v << 8) | static_cast<std::uint8_t>(d_[p_++]);
        return v;
    }

    std::int32_t i32()
    {
        return static_cast<std::int32_t>(u32());
    }

    int i16()
    {
        if (!need(2))
            return 0;
        const auto hi = static_cast<std::uint8_t>(d_[p_]);
        const auto lo = static_cast<std::uint8_t>(d_[p_ + 1]);
        p_ += 2;
        return static_cast<std::int16_t>(static_cast<std::uint16_t>((hi << 8) | lo));
    }

    float f32()
    {
        const std::uint32_t bits = u32();
        float f = 0.0f;
        std::memcpy(&f, &bits, sizeof f);
        return f;
    }

    // Reads inside one section, then restores the DATA bounds.
    bool enter(const char *name, Section *out)
    {
        const auto it = sections_.find(name);
        if (it == sections_.end())
            return false;
        *out = it->second;
        p_ = it->second.first;
        end_ = it->second.first + it->second.second;
        return true;
    }

    bool read_strings()
    {
        strings_.assign(1, std::string());
        Section s;
        if (!enter("STRN", &s))
            return true;
        while (ok_ && p_ < end_)
        {
            const int n = static_cast<std::uint16_t>(i16());
            const std::string_view raw = bytes(static_cast<std::size_t>(n) * 2);
            std::string utf8;
            for (std::size_t i = 0; i + 1 < raw.size(); i += 2)
            {
                const unsigned c = (static_cast<std::uint8_t>(raw[i]) << 8) |
                                   static_cast<std::uint8_t>(raw[i + 1]);
                if (c < 0x80)
                {
                    utf8 += static_cast<char>(c);
                }
                else if (c < 0x800)
                {
                    utf8 += static_cast<char>(0xc0 | (c >> 6));
                    utf8 += static_cast<char>(0x80 | (c & 0x3f));
                }
                else
                {
                    utf8 += static_cast<char>(0xe0 | (c >> 12));
                    utf8 += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
                    utf8 += static_cast<char>(0x80 | (c & 0x3f));
                }
            }
            strings_.push_back(std::move(utf8));
        }
        return ok_;
    }

    template <std::size_t N>
    bool read_floats(const char *name, std::vector<std::array<float, N>> *out)
    {
        Section s;
        if (!enter(name, &s))
            return true;
        while (ok_ && end_ - p_ >= 4 * N)
        {
            std::array<float, N> v{};
            for (float &f : v)
                f = f32();
            out->push_back(v);
        }
        return ok_;
    }

    bool read_figures()
    {
        Section s;
        if (!enter("CUST", &s))
            return true;
        while (ok_ && p_ < end_)
        {
            const std::size_t start = p_ - s.first;
            const std::uint32_t len = u32();
            const std::size_t next = p_ + len;
            Figure f;
            f.box_w = f32();
            f.box_h = f32();
            const std::uint32_t n = u32();
            if (!ok_ || n > (end_ - p_) / 24)
                return fail("figure larger than its section");
            for (std::uint32_t k = 0; k < n; ++k)
            {
                std::array<float, 6> pt{};
                for (float &v : pt)
                    v = f32();
                f.points.push_back(pt);
            }
            figure_at_[start] = static_cast<int>(doc_->figures.size());
            doc_->figures.push_back(std::move(f));
            if (next > end_)
                return fail("figure larger than its section");
            p_ = next;
        }
        return ok_;
    }

    const std::string &string_at(int index)
    {
        if (index < 0 || static_cast<std::size_t>(index) >= strings_.size())
        {
            fail("string index out of range");
            return strings_[0];
        }
        return strings_[static_cast<std::size_t>(index)];
    }

    // The class and its bases, the element's own class first. An unknown
    // class is recorded and read as a plain XuiElement; when that does not
    // fit, the property count check fails naming it.
    std::vector<const ClassDef *> hierarchy(const std::string &name)
    {
        std::vector<const ClassDef *> out;
        const ClassDef *c = find_class(name);
        if (!c)
        {
            unknown_ = name;
            bool listed = false;
            for (const std::string &u : doc_->unknown_classes)
                listed |= u == name;
            if (!listed)
                doc_->unknown_classes.push_back(name);
            c = find_class("XuiElement");
        }
        while (c && out.size() < 16)
        {
            out.push_back(c);
            c = c->base[0] ? find_class(c->base) : nullptr;
        }
        return out;
    }

    Value value(const PropDef &def, int depth)
    {
        Value v;
        switch (def.type)
        {
        case PropType::boolean:
            v.v = u8() != 0;
            break;
        case PropType::integer:
            v.v = i32();
            break;
        case PropType::unsigned_:
            v.v = u32();
            break;
        case PropType::string:
            v.v = string_at(i16());
            break;
        case PropType::floating:
            v.v = f32();
            break;
        case PropType::vector:
        {
            const std::int32_t i = i32();
            if (i < 0 || static_cast<std::size_t>(i) >= vects_.size())
                fail("vector index out of range");
            else
                v.v = vects_[static_cast<std::size_t>(i)];
            break;
        }
        case PropType::quaternion:
        {
            const std::int32_t i = i32();
            if (i < 0 || static_cast<std::size_t>(i) >= quats_.size())
                fail("quaternion index out of range");
            else
                v.v = quats_[static_cast<std::size_t>(i)];
            break;
        }
        case PropType::color:
        {
            Argb c;
            c.a = u8();
            c.r = u8();
            c.g = u8();
            c.b = u8();
            v.v = c;
            break;
        }
        case PropType::custom:
        {
            const std::int32_t ref = i32();
            const auto at =
                figure_at_.find(static_cast<std::size_t>(static_cast<std::uint32_t>(ref)));
            if (at != figure_at_.end())
                v.v = FigureRef{at->second};
            else if (ref >= 0 && static_cast<std::size_t>(ref) < doc_->figures.size())
                v.v = FigureRef{ref};
            else
                fail("figure reference out of range");
            break;
        }
        case PropType::object:
            v.v = compound(def, depth + 1);
            break;
        }
        return v;
    }

    Value prop(const PropDef &def, bool read_count, int depth)
    {
        if (!def.indexed)
            return value(def, depth);
        const int count = read_count ? u8() : 1;
        auto list = std::make_shared<List>();
        for (int i = 0; i < count && ok_; ++i)
            list->push_back(value(def, depth));
        if (!read_count)
            return list->empty() ? Value{} : (*list)[0];
        Value v;
        v.v = list;
        return v;
    }

    std::shared_ptr<Props> compound(const PropDef &def, int depth)
    {
        auto out = std::make_shared<Props>();
        const ClassDef *cls = def.object_class ? find_class(def.object_class) : nullptr;
        if (!cls)
        {
            fail(std::string("no class for object property ") + def.name);
            return out;
        }
        if (depth > kMaxDepth)
        {
            fail("objects nested too deep");
            return out;
        }
        i16(); // how many values follow
        u8();  // depth
        const int masks = cls->count > 0 ? (cls->count + 7) / 8 : 1;
        read_masked(*cls, masks, out.get(), depth);
        return out;
    }

    // Masks come last-first; bit b of mask i is property i * 8 + b.
    void read_masked(const ClassDef &cls, int mask_count, Props *out, int depth)
    {
        std::vector<std::uint8_t> masks(static_cast<std::size_t>(mask_count));
        for (int i = mask_count - 1; i >= 0; --i)
            masks[static_cast<std::size_t>(i)] = u8();
        for (int i = 0; i < mask_count && ok_; ++i)
        {
            for (int b = 0; b < 8 && ok_; ++b)
            {
                const int at = i * 8 + b;
                if (!(masks[static_cast<std::size_t>(i)] & (1u << b)))
                    continue;
                if (at >= cls.count)
                {
                    fail(std::string("property beyond the table of ") + cls.name);
                    return;
                }
                out->set(cls.props[at].name, prop(cls.props[at], true, depth));
            }
        }
    }

    Props properties(const std::string &cls, int depth)
    {
        Props out;
        const int count = i16();
        const std::vector<const ClassDef *> chain = hierarchy(cls);
        for (auto it = chain.rbegin(); it != chain.rend() && ok_; ++it)
        {
            const std::uint8_t packed = u8();
            if (packed == 0)
                continue;
            read_masked(**it, packed & 7, &out, depth);
        }
        if (ok_ && static_cast<int>(out.items.size()) != count)
        {
            if (!unknown_.empty())
                fail("unknown class " + unknown_);
            else
                fail(cls + ": property count does not match");
        }
        unknown_.clear();
        return out;
    }

    Element read_element(const Element *, int depth)
    {
        Element e;
        if (depth > kMaxDepth)
        {
            fail("elements nested too deep");
            return e;
        }
        e.cls = string_at(i16());
        const std::uint8_t flags = u8();
        if (!ok_)
            return e;
        if (flags & 1)
            e.props = properties(e.cls, depth);
        if (flags & 2)
        {
            const std::int32_t n = i32();
            if (n < 0 || static_cast<std::size_t>(n) > end_ - p_)
            {
                fail("bad child count");
                return e;
            }
            for (std::int32_t i = 0; i < n && ok_; ++i)
                e.children.push_back(read_element(&e, depth + 1));
        }
        if (flags & 4)
        {
            const std::int32_t n = i32();
            if (n < 0 || static_cast<std::size_t>(n) > end_ - p_)
            {
                fail("bad frame count");
                return e;
            }
            for (std::int32_t i = 0; i < n && ok_; ++i)
            {
                NamedFrame f;
                f.name = string_at(i16());
                f.frame = i32();
                f.command = u8();
                const int target = i16();
                if (target > 0)
                    f.target = string_at(target);
                e.frames.push_back(std::move(f));
            }
            if (!e.children.empty() && ok_)
            {
                const std::int32_t t = i32();
                if (t < 0 || static_cast<std::size_t>(t) > end_ - p_)
                {
                    fail("bad timeline count");
                    return e;
                }
                for (std::int32_t i = 0; i < t && ok_; ++i)
                    e.timelines.push_back(timeline(e, depth));
            }
        }
        return e;
    }

    Timeline timeline(const Element &owner, int depth)
    {
        Timeline t;
        t.target = string_at(i16());
        const Element *child = nullptr;
        for (const Element &c : owner.children)
        {
            if (c.id() == t.target)
                child = &c;
        }
        if (!child)
        {
            fail("timeline for a missing element " + t.target);
            return t;
        }
        const std::vector<const ClassDef *> chain = hierarchy(child->cls);
        unknown_.clear();
        const std::int32_t n = i32();
        if (n < 0 || static_cast<std::size_t>(n) > end_ - p_)
        {
            fail("bad property count in a timeline");
            return t;
        }
        std::vector<const PropDef *> defs;
        for (std::int32_t i = 0; i < n && ok_; ++i)
        {
            const std::uint8_t packed = u8();
            const int levels = packed & 0x7f;
            const bool indexed = (packed & 0x80) != 0;
            const std::uint8_t class_at = u8();
            if (!ok_ || class_at >= chain.size())
            {
                fail("timeline class out of range");
                return t;
            }
            const ClassDef *cls = chain[class_at];
            const PropDef *def = nullptr;
            std::string path;
            for (int j = 0; j < levels && ok_; ++j)
            {
                const std::uint8_t at = u8();
                if (!cls || at >= cls->count)
                {
                    fail("timeline property out of range");
                    return t;
                }
                def = &cls->props[at];
                if (!path.empty())
                    path += '.';
                path += def->name;
                if (j != levels - 1)
                    cls = def->object_class ? find_class(def->object_class) : nullptr;
            }
            if (!def)
            {
                fail("empty timeline property");
                return t;
            }
            if (indexed)
                path += "[" + std::to_string(i32()) + "]";
            t.paths.push_back(std::move(path));
            defs.push_back(def);
        }
        const std::int32_t keys = i32();
        if (keys < 0 || static_cast<std::size_t>(keys) > end_ - p_)
        {
            fail("bad key count");
            return t;
        }
        for (std::int32_t k = 0; k < keys && ok_; ++k)
        {
            Key key;
            key.frame = i32();
            key.interpolation = u8();
            key.ease_in = u8();
            key.ease_out = u8();
            key.ease_scale = u8();
            for (const PropDef *def : defs)
                key.values.push_back(prop(*def, false, depth));
            t.keys.push_back(std::move(key));
        }
        return t;
    }

    std::string_view d_;
    Document *doc_;
    std::string *error_;
    std::size_t end_ = 0;
    std::size_t p_ = 0;
    bool ok_ = true;
    std::string unknown_;
    std::unordered_map<std::string, Section> sections_;
    std::vector<std::string> strings_;
    std::vector<std::array<float, 3>> vects_;
    std::vector<std::array<float, 4>> quats_;
    std::unordered_map<std::size_t, int> figure_at_;
};

} // namespace

bool read_xur(std::string_view bytes, Document *out, std::string *error)
{
    *out = Document{};
    Reader reader(bytes, out, error);
    return reader.run();
}

} // namespace hui::xui
