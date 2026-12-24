// Dashboard looks - Tests for the Xbox 360's on-screen keyboard (looks/keypad.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "looks/keypad.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>

namespace hui
{
namespace
{

using looks::Keypad;
using Result = looks::Keypad::Result;

class LooksKeypadTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
        keys_.open("", 12);
    }
    Result press(Action action)
    {
        InputFrame input;
        input.pressed = input.held = action_bit(action);
        return keys_.handle(input, feedback_);
    }
    Result go(Direction way, int times = 1)
    {
        InputFrame input;
        input.nav = way;
        Result last = Result::none;
        for (int i = 0; i < times; ++i)
            last = keys_.handle(input, feedback_);
        return last;
    }

    Keypad keys_;
    app::Feedback feedback_;
};

TEST_F(LooksKeypadTest, StartsOnTheLetterGAndTypesIt)
{
    EXPECT_EQ(keys_.focused(), "g");
    EXPECT_EQ(press(Action::confirm), Result::changed);
    EXPECT_EQ(press(Action::north), Result::changed);
    EXPECT_EQ(keys_.text(), "g ");
    EXPECT_EQ(press(Action::west), Result::changed);
    EXPECT_EQ(keys_.text(), "g");
}

TEST_F(LooksKeypadTest, ARealKeyboardTypesWholeCharacters)
{
    InputFrame input;
    input.typed = "\xC3\xA7\xC3\xA3"; // ç ã
    EXPECT_EQ(keys_.handle(input, feedback_), Result::changed);
    EXPECT_EQ(keys_.text(), "\xC3\xA7\xC3\xA3");
    EXPECT_TRUE(feedback_.keypad_up);
    InputFrame erase;
    erase.erases = 1;
    EXPECT_EQ(keys_.handle(erase, feedback_), Result::changed);
    EXPECT_EQ(keys_.text(), "\xC3\xA7");
    feedback_.clear();
    EXPECT_FALSE(feedback_.keypad_up);
}

// Twelve bytes: five letters and three of two bytes leave one, not half.
TEST_F(LooksKeypadTest, TypingNeverSplitsACharacterAtTheLimit)
{
    InputFrame input;
    input.typed = "abcde\xC3\xA7\xC3\xA7\xC3\xA7\xC3\xA7";
    keys_.handle(input, feedback_);
    EXPECT_EQ(keys_.text(), "abcde\xC3\xA7\xC3\xA7\xC3\xA7");
}

TEST_F(LooksKeypadTest, EveryPageHasFortyKeysEachOnce)
{
    for (const Action page : {Action::l3, Action::jump_prev, Action::jump_next})
    {
        keys_.open("", 12);
        press(page);
        go(Direction::up, 2);
        go(Direction::left, 4);
        std::set<std::string> seen;
        for (int row = 0; row < 4; ++row)
        {
            for (int column = 0; column < 10; ++column)
            {
                EXPECT_FALSE(keys_.focused().empty());
                seen.insert(keys_.focused());
                go(Direction::right);
            }
            go(Direction::right, 2); // past the tall keys, to the first column
            go(Direction::down);
        }
        EXPECT_EQ(seen.size(), 40u);
    }
}

TEST_F(LooksKeypadTest, TheCursorTypesAndDeletesInTheMiddle)
{
    keys_.open("ab\xC3\xA9"
               "d",
               12);
    press(Action::page_prev);
    press(Action::page_prev);
    EXPECT_EQ(keys_.cursor(), 2u); // over the whole of the accented letter
    press(Action::confirm);
    EXPECT_EQ(keys_.text(), "abg\xC3\xA9"
                            "d");
    press(Action::page_next);
    press(Action::west);
    EXPECT_EQ(keys_.text(), "abgd");
    EXPECT_EQ(keys_.cursor(), 3u);
}

TEST_F(LooksKeypadTest, CapsHoldsForLettersAndAccentsAndTurnsOff)
{
    go(Direction::right);
    press(Action::l3);
    EXPECT_EQ(keys_.focused(), "H");
    press(Action::jump_next);
    EXPECT_EQ(keys_.page(), Keypad::Page::accents);
    EXPECT_EQ(keys_.focused(), "\xC3\x99"); // U with a grave
    press(Action::l3);
    EXPECT_EQ(keys_.focused(), "\xC3\xB9");
    press(Action::jump_next);
    EXPECT_EQ(keys_.focused(), "h");
}

TEST_F(LooksKeypadTest, TheTallKeysDoWhatTheirButtonsDo)
{
    go(Direction::left, 5); // Symbols, beside the third row
    EXPECT_EQ(press(Action::confirm), Result::none);
    EXPECT_EQ(keys_.page(), Keypad::Page::symbols);
    go(Direction::down); // Caps
    press(Action::confirm);
    EXPECT_TRUE(keys_.caps());
    go(Direction::left); // round to Done
    EXPECT_EQ(press(Action::confirm), Result::done);
    EXPECT_EQ(press(Action::menu), Result::done);
    EXPECT_EQ(press(Action::back), Result::cancelled);
}

TEST_F(LooksKeypadTest, BackspaceAndSpaceAreOneKeyEach)
{
    press(Action::confirm);
    go(Direction::down, 2);
    EXPECT_EQ(press(Action::confirm), Result::changed); // Backspace
    EXPECT_EQ(keys_.text(), "");
    go(Direction::right);
    EXPECT_EQ(press(Action::confirm), Result::changed);
    EXPECT_EQ(keys_.text(), " ");
}

TEST_F(LooksKeypadTest, NoMoreThanWhatFits)
{
    for (int i = 0; i < 20; ++i)
        press(Action::confirm);
    EXPECT_EQ(keys_.text().size(), 12u);
    EXPECT_EQ(press(Action::confirm), Result::none);
}

TEST_F(LooksKeypadTest, AHeldSquareKeepsDeleting)
{
    keys_.open("abcdefgh", 12);
    press(Action::west);
    InputFrame held;
    held.held = action_bit(Action::west);
    for (int i = 0; i < 60; ++i)
    {
        keys_.update(1.0f / 60.0f);
        keys_.handle(held, feedback_);
    }
    EXPECT_LT(keys_.text().size(), 4u);
}

TEST_F(LooksKeypadTest, TheTopRowLeadsOutOnlyWhenAsked)
{
    go(Direction::up, 2);
    EXPECT_EQ(go(Direction::up), Result::none);
    keys_.open("", 12);
    keys_.set_exits_up(true);
    go(Direction::up, 2);
    EXPECT_EQ(go(Direction::up), Result::up);
}

} // namespace
} // namespace hui
