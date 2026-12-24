// ORION Media Center - Form: the rows of a page, their values, the focus and the sounds.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/input.hpp"
#include "ui/feedback.hpp"

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace hui::ui
{

// What handle() reports. One event per frame is enough for a pad-driven UI.
enum class Event : std::uint8_t
{
    none,
    moved,     // the focus went to another item
    changed,   // a value changed
    activated, // confirm was pressed on the focused item
    cancelled, // back was pressed
    refused,   // the input could not be honoured (an edge, a disabled item)
};

// A soft refusal at x on screen: a quiet error cue and a short rumble. Silent
// when the input is an auto-repeat, so holding a direction against an edge
// does not machine-gun the sound. Returns Event::refused for convenience.
Event refuse(Feedback &feedback, const InputFrame &input, float x);

enum class FormRowKind : std::uint8_t
{
    toggle, // a switch
    choice, // one value from a list, which stops at its ends
    action, // a button-like row that returns Event::activated
    value,  // read-only: a label and a text
};

// One row. The add_* builders of Form fill it in and return it, so the
// optional parts are set on the result:
//   form.add_toggle(kHdr, "HDR", true).description = "For screens that have it";
struct FormRow
{
    FormRowKind kind = FormRowKind::value;
    int id = 0; // yours; what changed_id() and the getters use
    std::string label;
    std::string description;          // what help_text() says while it is focused
    bool disabled = false;            // focusable and dimmed; every input is refused
    bool on = false;                  // toggle
    std::vector<std::string> options; // choice
    int index = 0;
    std::string text; // value, and the trailing text of an action
};

// The rows of a settings page: up and down move, left, right and confirm
// edit the focused one. Each look draws them its own way.
//
//   switch (form.handle(input, feedback))
//   {
//   case ui::Event::changed:   apply(form.changed_id()); break;
//   case ui::Event::activated: run(form.changed_id());   break;
//   default: break;
//   }
class Form
{
  public:
    // The reference stays valid until clear().
    FormRow &add_toggle(int id, std::string label, bool on);
    FormRow &add_choice(int id, std::string label, std::vector<std::string> options, int index);
    FormRow &add_action(int id, std::string label);
    FormRow &add_value(int id, std::string label, std::string text);
    void clear();

    int row_count() const
    {
        return static_cast<int>(rows_.size());
    }
    const FormRow &row_at(int index) const
    {
        return rows_[static_cast<std::size_t>(index)];
    }

    // By row id; one the form does not have reads as nothing.
    bool toggle_value(int id) const;
    int choice_index(int id) const;
    const std::string &choice_text(int id) const;
    const std::string &value_text(int id) const;
    void set_value_text(int id, std::string text);

    Event handle(const InputFrame &input, Feedback &feedback);

    // The focused row's index and id; -1 when no row takes the focus (the
    // read-only ones do not).
    int focus() const
    {
        return focus_;
    }
    int focus_id() const;
    // Silent. A row that takes no focus hands it to the next that does.
    void set_focus(int index);
    void focus_row(int id);
    // The row the last changed or activated event was about.
    int changed_id() const
    {
        return changed_id_;
    }
    const std::string &help_text() const;

  private:
    FormRow &add(FormRowKind kind, int id, std::string label);
    const FormRow *row(int id) const;
    bool focusable(int index) const;
    int next(int from, int direction) const;
    Event flip(FormRow &row, bool on, Feedback &feedback, float x);
    Event pick(FormRow &row, int direction, bool round, const InputFrame &input, Feedback &feedback,
               float x);

    std::deque<FormRow> rows_; // a deque: add_* must not move the rows already returned
    int focus_ = -1;
    int changed_id_ = 0;
};

} // namespace hui::ui
