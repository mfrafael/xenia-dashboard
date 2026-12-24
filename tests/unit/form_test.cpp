// ORION Media Center - Tests: a page's rows, what edits them and how they sound.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/form.hpp"

#include <gtest/gtest.h>

namespace hui
{
namespace
{

using audio::Cue;
using ui::Event;

enum Id
{
    kSwitch = 1,
    kChoice,
    kValue,
    kAction,
    kLocked,
};

class FormTest : public ::testing::Test
{
  protected:
    FormTest()
    {
        form_.add_toggle(kSwitch, "Switch", false).description = "What the switch does";
        form_.add_choice(kChoice, "Choice", {"One", "Two", "Three"}, 0);
        form_.add_value(kValue, "Value", "Read only");
        form_.add_action(kAction, "Action");
        form_.add_toggle(kLocked, "Locked", true).disabled = true;
    }
    Event nav(Direction direction, bool held = false)
    {
        InputFrame input;
        input.nav = direction;
        input.nav_repeat = held;
        return send(input);
    }
    Event press(Action action)
    {
        InputFrame input;
        input.pressed = action_bit(action);
        return send(input);
    }
    Event send(const InputFrame &input)
    {
        feedback_.clear();
        return form_.handle(input, feedback_);
    }
    // The pitch the last input asked this cue to play at; 0 when it did not.
    float pitch(Cue cue) const
    {
        for (const audio::CueEvent &event : feedback_.cues)
        {
            if (event.cue == cue)
                return event.pitch;
        }
        return 0.0f;
    }

    ui::Feedback feedback_;
    ui::Form form_;
};

TEST_F(FormTest, TheFocusSkipsReadOnlyRowsAndStopsAtTheEnds)
{
    EXPECT_EQ(form_.focus_id(), kSwitch);
    EXPECT_EQ(form_.help_text(), "What the switch does");
    EXPECT_EQ(nav(Direction::up), Event::refused);
    EXPECT_GT(pitch(Cue::error), 0.0f);
    EXPECT_EQ(nav(Direction::up, true), Event::refused);
    EXPECT_TRUE(feedback_.cues.empty()); // held against the edge
    EXPECT_EQ(nav(Direction::down), Event::moved);
    EXPECT_GT(pitch(Cue::focus), 0.0f);
    EXPECT_TRUE(form_.help_text().empty());
    EXPECT_EQ(nav(Direction::down), Event::moved);
    EXPECT_EQ(form_.focus_id(), kAction);
    form_.focus_row(kValue); // takes none: the next that does
    EXPECT_EQ(form_.focus_id(), kAction);
}

TEST_F(FormTest, ASwitchFlipsWithConfirmAndDirections)
{
    EXPECT_EQ(press(Action::confirm), Event::changed);
    EXPECT_TRUE(form_.toggle_value(kSwitch));
    EXPECT_EQ(form_.changed_id(), kSwitch);
    EXPECT_GT(pitch(Cue::toggle), 1.0f); // up for on
    EXPECT_EQ(nav(Direction::right), Event::refused);
    EXPECT_EQ(nav(Direction::left), Event::changed);
    EXPECT_FALSE(form_.toggle_value(kSwitch));
    EXPECT_LT(pitch(Cue::toggle), 1.0f); // down for off
}

TEST_F(FormTest, AChoiceStopsAtItsEndsButConfirmGoesRound)
{
    form_.focus_row(kChoice);
    EXPECT_EQ(nav(Direction::left), Event::refused);
    EXPECT_EQ(nav(Direction::right), Event::changed);
    EXPECT_EQ(press(Action::confirm), Event::changed);
    EXPECT_EQ(form_.choice_text(kChoice), "Three");
    EXPECT_EQ(nav(Direction::right), Event::refused);
    EXPECT_EQ(press(Action::confirm), Event::changed);
    EXPECT_EQ(form_.choice_index(kChoice), 0);
    EXPECT_EQ(form_.changed_id(), kChoice);
}

TEST_F(FormTest, AnActionActivatesAndADisabledRowRefuses)
{
    form_.focus_row(kAction);
    // Left and right are the screen's to use on a row that has no use for them.
    EXPECT_EQ(nav(Direction::right), Event::none);
    EXPECT_TRUE(feedback_.cues.empty());
    EXPECT_EQ(press(Action::confirm), Event::activated);
    EXPECT_EQ(form_.changed_id(), kAction);
    EXPECT_GT(pitch(Cue::select), 0.0f);
    form_.focus_row(kLocked);
    EXPECT_EQ(press(Action::confirm), Event::refused);
    EXPECT_EQ(nav(Direction::left), Event::refused);
    EXPECT_TRUE(form_.toggle_value(kLocked));
    EXPECT_EQ(press(Action::back), Event::cancelled);
}

TEST_F(FormTest, ValuesAreReadById)
{
    form_.set_value_text(kValue, "Changed");
    EXPECT_EQ(form_.row_at(2).text, "Changed");
    EXPECT_FALSE(form_.toggle_value(99));
    EXPECT_TRUE(form_.choice_text(99).empty());
    form_.clear();
    EXPECT_EQ(form_.focus_id(), -1);
    EXPECT_EQ(press(Action::confirm), Event::none);
}

} // namespace
} // namespace hui
