// Xenia Dashboard - Tests for the notification pill.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shell.hpp"
#include "ui/toast.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>

namespace hui
{
namespace
{

Settings *chosen = nullptr;

struct Still final : app::Concept
{
    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo one = []
        {
            app::ConceptInfo info{};
            info.id = "still";
            info.name = "Still";
            info.tagline = "";
            return info;
        }();
        return one;
    }
    void update(const InputFrame &, float, app::Feedback &) override
    {
    }
    void draw(app::Frame &) const override
    {
    }
    void draw_help(gfx::DrawList &, const looks::HelpPanel &) const override
    {
    }
};

std::unique_ptr<app::Concept> still(app::Context &context)
{
    chosen = &context.settings;
    return std::make_unique<Still>();
}

class ToastTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        fonts_.semibold.font = &face_;
    }
    gfx::Font face_;
    ui::Fonts fonts_;
};

TEST_F(ToastTest, ItRestsAtTheTopRight)
{
    const gfx::Rect box = ui::toast_box(fonts_, "Title", "Text", 1.0f, 3.0f, false);
    EXPECT_FLOAT_EQ(box.x + box.w, 1824.0f); // 5 % of the width from the edge
    EXPECT_NEAR(box.y, 65.0f, 0.5f);         // 6 % of the height from the top
    // A tenth under the 1.x's 576 to 998 by 128.
    EXPECT_NEAR(box.w, 518.4f, 0.1f);
    EXPECT_NEAR(box.h, 115.2f, 0.1f);
}

TEST_F(ToastTest, ItComesFromTheRightAndGoesBack)
{
    EXPECT_GE(ui::toast_box(fonts_, "T", "t", 0.0f, 5.0f, false).x, 1920.0f);
    EXPECT_GE(ui::toast_box(fonts_, "T", "t", 5.0f, 0.0f, false).x, 1920.0f);
    // Reduced motion: it only fades.
    EXPECT_LT(ui::toast_box(fonts_, "T", "t", 0.0f, 5.0f, true).x, 1824.0f);
}

TEST_F(ToastTest, ANoticeSoundsOnceAndIsSilentWhenOff)
{
    const library::Library library;
    const app::ConceptFactory designs[] = {&still};
    app::Shell shell(fonts_, library, ::testing::TempDir() + "toast", designs);
    shell.update(InputFrame{}, 0.016f); // welcomed
    shell.notify("Something happened");
    EXPECT_EQ(shell.notice_title(), "Xenia Dashboard");
    shell.update(InputFrame{}, 0.016f);
    ASSERT_EQ(shell.feedback().cues.size(), 1u);
    EXPECT_EQ(shell.feedback().cues[0].cue, audio::Cue::modal_open);
    shell.update(InputFrame{}, 0.016f);
    EXPECT_TRUE(shell.feedback().cues.empty());

    chosen->notice_halves = 0;
    shell.notify("Unheard");
    shell.update(InputFrame{}, 0.016f);
    EXPECT_NE(shell.notice(), "Unheard");
    EXPECT_TRUE(shell.feedback().cues.empty());
}

} // namespace
} // namespace hui
