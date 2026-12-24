// ORION Media Center - Form: the rows of a page, their values, the focus and the sounds.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/form.hpp"

#include "core/tween.hpp"
#include "ui/motion.hpp"

#include <algorithm>

namespace hui::ui
{

namespace
{

const std::string kNoText;

// Where on screen the rows are, and their values: a sound comes from there.
constexpr float kMiddle = 960.0f;
constexpr float kValues = 1225.0f;

} // namespace

Event refuse(Feedback &feedback, const InputFrame &input, float x)
{
    if (input.nav_repeat)
        return Event::refused;
    feedback.play(audio::Cue::error, 1.0f, pan_for_x(x), 0.6f);
    feedback.rumble(0.25f, 0.05f);
    return Event::refused;
}

FormRow &Form::add(FormRowKind kind, int id, std::string label)
{
    FormRow &row = rows_.emplace_back();
    row.kind = kind;
    row.id = id;
    row.label = std::move(label);
    if (focus_ < 0 && focusable(row_count() - 1))
        focus_ = row_count() - 1;
    return row;
}

FormRow &Form::add_toggle(int id, std::string label, bool on)
{
    FormRow &row = add(FormRowKind::toggle, id, std::move(label));
    row.on = on;
    return row;
}

FormRow &Form::add_choice(int id, std::string label, std::vector<std::string> options, int index)
{
    FormRow &row = add(FormRowKind::choice, id, std::move(label));
    row.options = std::move(options);
    row.index = std::clamp(index, 0, std::max(static_cast<int>(row.options.size()) - 1, 0));
    return row;
}

FormRow &Form::add_action(int id, std::string label)
{
    return add(FormRowKind::action, id, std::move(label));
}

FormRow &Form::add_value(int id, std::string label, std::string text)
{
    FormRow &row = add(FormRowKind::value, id, std::move(label));
    row.text = std::move(text);
    return row;
}

void Form::clear()
{
    rows_.clear();
    focus_ = -1;
    changed_id_ = 0;
}

const FormRow *Form::row(int id) const
{
    const auto at =
        std::find_if(rows_.begin(), rows_.end(), [id](const FormRow &one) { return one.id == id; });
    return at != rows_.end() ? &*at : nullptr;
}

bool Form::toggle_value(int id) const
{
    const FormRow *found = row(id);
    return found != nullptr && found->on;
}

int Form::choice_index(int id) const
{
    const FormRow *found = row(id);
    return found != nullptr ? found->index : 0;
}

const std::string &Form::choice_text(int id) const
{
    const FormRow *found = row(id);
    return found != nullptr && !found->options.empty()
               ? found->options[static_cast<std::size_t>(found->index)]
               : kNoText;
}

const std::string &Form::value_text(int id) const
{
    const FormRow *found = row(id);
    return found != nullptr ? found->text : kNoText;
}

void Form::set_value_text(int id, std::string text)
{
    for (FormRow &one : rows_)
    {
        if (one.id == id)
        {
            one.text = std::move(text);
            return;
        }
    }
}

bool Form::focusable(int index) const
{
    return row_at(index).kind != FormRowKind::value;
}

// The next row that takes the focus, or -1.
int Form::next(int from, int direction) const
{
    for (int i = from + direction; i >= 0 && i < row_count(); i += direction)
    {
        if (focusable(i))
            return i;
    }
    return -1;
}

void Form::set_focus(int index)
{
    if (rows_.empty())
        return;
    index = std::clamp(index, 0, row_count() - 1);
    if (!focusable(index))
    {
        const int after = next(index, 1);
        index = after >= 0 ? after : next(index, -1);
    }
    if (index >= 0)
        focus_ = index;
}

void Form::focus_row(int id)
{
    for (int i = 0; i < row_count(); ++i)
    {
        if (row_at(i).id == id)
        {
            set_focus(i);
            return;
        }
    }
}

int Form::focus_id() const
{
    return focus_ >= 0 ? row_at(focus_).id : -1;
}

const std::string &Form::help_text() const
{
    return focus_ >= 0 ? row_at(focus_).description : kNoText;
}

Event Form::flip(FormRow &row, bool on, Feedback &feedback, float x)
{
    row.on = on;
    changed_id_ = row.id;
    // Up for on, down for off: the ear knows the state without looking.
    feedback.play(audio::Cue::toggle, on ? 1.06f : 0.94f, pan_for_x(x));
    return Event::changed;
}

// The option beside the one chosen; `round` goes on from the other end.
Event Form::pick(FormRow &row, int direction, bool round, const InputFrame &input,
                 Feedback &feedback, float x)
{
    const int count = static_cast<int>(row.options.size());
    int to = row.index + direction;
    if (to < 0 || to >= count)
    {
        if (!round || input.nav_repeat || count < 2)
            return refuse(feedback, input, x);
        to = direction > 0 ? 0 : count - 1;
    }
    row.index = to;
    changed_id_ = row.id;
    feedback.play(audio::Cue::toggle, direction > 0 ? 1.05f : 0.95f, pan_for_x(x));
    return Event::changed;
}

Event Form::handle(const InputFrame &input, Feedback &feedback)
{
    if (focus_ < 0)
        return Event::none;
    if (input.nav == Direction::up || input.nav == Direction::down)
    {
        const int to = next(focus_, input.nav == Direction::down ? 1 : -1);
        if (to < 0)
            return refuse(feedback, input, kMiddle);
        focus_ = to;
        const float along = row_count() > 1
                                ? static_cast<float>(focus_) / static_cast<float>(row_count() - 1)
                                : 0.0f;
        feedback.play(audio::Cue::focus, tween::lerp(1.05f, 0.95f, along), pan_for_x(kMiddle));
        return Event::moved;
    }

    FormRow &row = rows_[static_cast<std::size_t>(focus_)];
    if (input.nav == Direction::left || input.nav == Direction::right)
    {
        if (row.kind != FormRowKind::toggle && row.kind != FormRowKind::choice)
            return Event::none;
        if (row.disabled)
            return refuse(feedback, input, kMiddle);
        const bool right = input.nav == Direction::right;
        if (row.kind == FormRowKind::choice)
            return pick(row, right ? 1 : -1, false, input, feedback, kValues);
        // Spatial, like a switch: right is on, left is off.
        return row.on == right ? refuse(feedback, input, kValues)
                               : flip(row, right, feedback, kValues);
    }
    if (input.is_pressed(Action::confirm))
    {
        if (row.disabled)
            return refuse(feedback, input, kMiddle);
        if (row.kind == FormRowKind::toggle)
            return flip(row, !row.on, feedback, kMiddle);
        // Confirm always finds a next option: it goes round at the end.
        if (row.kind == FormRowKind::choice)
            return pick(row, 1, true, input, feedback, kMiddle);
        changed_id_ = row.id;
        feedback.play(audio::Cue::select, 1.0f, pan_for_x(kMiddle));
        feedback.rumble(0.3f, 0.04f);
        return Event::activated;
    }
    if (input.is_pressed(Action::back))
    {
        feedback.play(audio::Cue::back, 1.0f, pan_for_x(kMiddle));
        return Event::cancelled;
    }
    return Event::none;
}

} // namespace hui::ui
