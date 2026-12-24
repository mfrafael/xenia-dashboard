// Dashboard looks - Tests for the shell telling a design it is being left (app/shell.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shell.hpp"
#include "library/library.hpp"
#include "ui/fonts.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>

namespace hui
{
namespace
{

int left_count[2] = {0, 0};

template <int N> class Counting : public app::Concept
{
  public:
    explicit Counting(app::Context &context) : context_(context)
    {
    }
    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{"counting", "Counting", "", {}, {}, {}};
        return kInfo;
    }
    void leave() override
    {
        ++left_count[N];
    }
    // Cross asks for the other design, as Settings' Dashboard page does.
    void update(const InputFrame &input, float, app::Feedback &) override
    {
        if (input.is_pressed(Action::confirm))
            context_.look_wanted = 1 - N;
    }
    void draw(app::Frame &) const override
    {
    }
    void draw_help(gfx::DrawList &, const looks::HelpPanel &) const override
    {
    }

  private:
    app::Context &context_;
};

template <int N> std::unique_ptr<app::Concept> make(app::Context &context)
{
    return std::make_unique<Counting<N>>(context);
}

// A design keeps what it must write until it is left: a swipe to another
// tells it first, so nothing waits in one that no longer runs.
TEST(ShellLeave, TheDesignSwipedAwayFromIsToldFirst)
{
    const ui::Fonts fonts;
    const library::Library library;
    const app::ConceptFactory designs[] = {&make<0>, &make<1>};
    app::Shell shell(fonts, library, ::testing::TempDir() + "shell-leave", designs);
    const std::size_t first = shell.current();
    shell.show(1 - first, false);
    EXPECT_EQ(left_count[first], 1);
    EXPECT_EQ(left_count[1 - first], 0);
}

TEST(ShellLeave, ADesignCanAskForAnother)
{
    const ui::Fonts fonts;
    const library::Library library;
    const app::ConceptFactory designs[] = {&make<0>, &make<1>};
    app::Shell shell(fonts, library, ::testing::TempDir() + "shell-ask", designs);
    const std::size_t first = shell.current();
    const int left = left_count[first];
    InputFrame cross;
    cross.pressed = action_bit(Action::confirm);
    shell.update(cross, 0.016f);
    EXPECT_EQ(shell.current(), 1 - first);
    EXPECT_EQ(left_count[first], left + 1);
    EXPECT_TRUE(shell.transitioning());
    ASSERT_EQ(shell.feedback().cues.size(), 1u);
    EXPECT_EQ(shell.feedback().cues[0].cue, audio::Cue::tab);
    // Once asked is once changed.
    shell.update(InputFrame{}, 0.016f);
    EXPECT_EQ(shell.current(), 1 - first);
}

TEST(Fonts, ALookWearsItsDashboardsFaceWhenItIsLoaded)
{
    gfx::Font faces[4];
    ui::Fonts fonts;
    fonts.regular.font = &faces[0];
    fonts.semibold.font = &faces[1];
    EXPECT_EQ(ui::with_face(fonts, ui::Face::segoe).regular.font, &faces[0]); // not loaded
    fonts.segoe.font = &faces[2];
    fonts.segoe_semibold.font = &faces[3];
    EXPECT_EQ(ui::with_face(fonts, ui::Face::segoe).regular.font, &faces[2]);
    EXPECT_EQ(ui::with_face(fonts, ui::Face::segoe).semibold.font, &faces[3]);
    EXPECT_EQ(ui::with_face(fonts, ui::Face::standard).semibold.font, &faces[1]);
}

} // namespace
} // namespace hui
