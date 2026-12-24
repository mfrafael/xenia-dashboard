// Dashboard looks - The dashboard's scene placed at a frame: visuals, anchors, timelines.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/scene.hpp"

#include <gtest/gtest.h>

#include <cmath>

#include <string>

#ifndef HUI_SOURCE_DIR
#define HUI_SOURCE_DIR "."
#endif

namespace
{

using hui::xui::Placed;
using hui::xui::Scene;

const Scene &scene()
{
    static Scene s = []
    {
        Scene loaded;
        std::string error;
        EXPECT_TRUE(loaded.load(std::string(HUI_SOURCE_DIR) + "/assets/looks/blades", &error))
            << error;
        return loaded;
    }();
    return s;
}

std::vector<const Placed *> with_id(const std::vector<Placed> &all, std::string_view id)
{
    std::vector<const Placed *> out;
    for (const Placed &p : all)
    {
        if (p.element->id() == id)
            out.push_back(&p);
    }
    return out;
}

float number(const Placed &p, const char *name)
{
    const auto *v = p.props.find(name);
    return v && v->floating() ? *v->floating() : -1.0f;
}

TEST(XuiScene, FrameNamesResolve)
{
    EXPECT_EQ(scene().frame_of("1To2End"), 21);
    EXPECT_EQ(scene().frame_of("nope"), -1);
}

TEST(XuiScene, TimelineHoldsAndInterpolates)
{
    const auto at11 = scene().flatten(11);
    const auto face11 = with_id(at11, "blade_top_face ");
    ASSERT_EQ(face11.size(), 1u);
    const auto *pos = face11[0]->props.find("Position");
    ASSERT_NE(pos, nullptr);
    EXPECT_NEAR((*pos->vector())[0], 65.537f, 1e-3f);

    const auto at15 = scene().flatten(15);
    const auto face15 = with_id(at15, "blade_top_face ");
    ASSERT_EQ(face15.size(), 1u);
    const float x = (*face15[0]->props.find("Position")->vector())[0];
    EXPECT_LT(x, 65.53f);
    EXPECT_GT(x, 59.21f);
}

TEST(XuiScene, AnchorsStretchTheBladeColour)
{
    const auto all = scene().flatten(21);
    bool wide = false;
    for (const Placed *p : with_id(all, "color_front"))
        wide |= number(*p, "Width") == 1120.0f;
    EXPECT_TRUE(wide);
}

TEST(XuiScene, AVisualsRootScaleSizesWhatItHolds)
{
    // blade_grey_rt's root is at Scale 0.9: the faces inside the blades come
    // out at 0.9 (and mirrored), the blade controls themselves stay put.
    const auto all = scene().flatten(21);
    const auto blade = with_id(all, "blade_1_grey_rt");
    ASSERT_EQ(blade.size(), 1u);
    EXPECT_NEAR(blade[0]->to_screen.a, 1.0f, 0.01f);
    EXPECT_NEAR(blade[0]->to_screen.tx, 844.0f, 10.0f);
    bool shrunk = false;
    for (const Placed *p : with_id(all, "blade face"))
        shrunk |= std::fabs(p->to_screen.a + 0.9f) < 0.01f;
    EXPECT_TRUE(shrunk);
}

TEST(XuiScene, AVisualsRootPositionMovesWhatItHolds)
{
    // blade_grey_rt's root sits 25 down: the faces inside the blades move
    // with it (their tabs then line up with the reference video's, just
    // above the names); the control stays where the scene put it. The
    // first right blade's face starts 23.9 above its control (48.9 in the
    // skin, less those 25).
    const auto all = scene().flatten(21);
    const auto blade = with_id(all, "blade_1_grey_rt");
    ASSERT_EQ(blade.size(), 1u);
    bool found = false;
    for (const Placed *p : with_id(all, "blade face"))
        found |= std::fabs(p->to_screen.ty - blade[0]->to_screen.ty + 23.93f) < 0.1f;
    EXPECT_TRUE(found);
}

TEST(XuiScene, OverridesCanFadeAnElement)
{
    hui::xui::Overrides o;
    o.fade.emplace_back("jewel1", 0.5f);
    const auto plain_all = scene().flatten(21);
    const auto faded_all = scene().flatten(21, o);
    const auto plain = with_id(plain_all, "jewel1");
    const auto faded = with_id(faded_all, "jewel1");
    ASSERT_FALSE(plain.empty());
    ASSERT_EQ(plain.size(), faded.size());
    for (std::size_t i = 0; i < plain.size(); ++i)
        EXPECT_FLOAT_EQ(faded[i]->opacity, plain[i]->opacity * 0.5f);
}

TEST(XuiScene, OverridesCanHideAnElementAndWhatItHolds)
{
    hui::xui::Overrides o;
    o.hidden.push_back("Tab5");
    // At System's rest the fifth tab's content shows; hidden, nothing of it.
    const int at = scene().frame_of("4To5End");
    ASSERT_GE(at, 0);
    EXPECT_FALSE(with_id(scene().flatten(at), "Tab5").empty());
    const auto all = scene().flatten(at, o);
    EXPECT_TRUE(with_id(all, "Tab5").empty());
    // Its children go with it.
    EXPECT_GT(scene().flatten(at).size(), all.size() + 1);
}

// The first stop of the swirl's ring pattern (thing2) where it is drawn.
float first_ring_stop(const std::vector<Placed> &all)
{
    const auto found = with_id(all, "thing2");
    if (found.empty())
        return -1.0f;
    const auto *fill = found[0]->props.find("Fill");
    const auto *gradient = fill && fill->object() ? fill->object()->find("Gradient") : nullptr;
    const auto *stops =
        gradient && gradient->object() ? gradient->object()->find("StopPos") : nullptr;
    if (!stops || !stops->list() || stops->list()->empty())
        return -1.0f;
    const auto *first = stops->list()->front().floating();
    return first ? *first : -1.0f;
}

TEST(XuiScene, VisualsPlayTheirOwnTimelinesInALoop)
{
    // The swirl's rings move out by one band over 450 frames (thing2), then
    // start again: each timeline in a visual loops at its own last key.
    EXPECT_NEAR(first_ring_stop(scene().flatten(21)), 0.0039f, 1e-3f);
    EXPECT_NEAR(first_ring_stop(scene().flatten(21, {}, 0)), 0.0039f, 1e-3f);
    EXPECT_NEAR(first_ring_stop(scene().flatten(21, {}, 225)), 0.0549f, 1e-3f);
    EXPECT_NEAR(first_ring_stop(scene().flatten(21, {}, 450 + 225)), 0.0549f, 1e-3f);
}

TEST(XuiScene, VisualsWithStatesStayInTheirDefaultState)
{
    // A visual with named frames (a button's Normal, Press, Disable) shows
    // states the program picks; its timelines are not a loop. At frame 4
    // the A legend would be disabled (its text at half opacity).
    const auto all = scene().flatten(21, {}, 4);
    const auto texts = with_id(all, "XuiText1");
    ASSERT_FALSE(texts.empty());
    for (const Placed *p : texts)
        EXPECT_FLOAT_EQ(p->opacity, 1.0f);
}

TEST(XuiScene, BlendModeOneFollowsTheGroup)
{
    // The tab's jewel shimmers through a group that subtracts
    // (Jewela_ainmation, mode 4); its figures say mode 1, which is the
    // group's own, not plain drawing (they would paint dark patches).
    const auto all = scene().flatten(21);
    const auto jewels = with_id(all, "jewel2");
    ASSERT_FALSE(jewels.empty());
    for (const Placed *p : jewels)
        EXPECT_EQ(p->blend, 4);
}

TEST(XuiScene, TheBackgroundIsTheDefaultThemesSwirl)
{
    // The dashboard's default theme is skin.xur: its BG_animation is the
    // swirl (three tilted ring patterns); the alternative themes' blade skins
    // put ripples there instead.
    const auto all = scene().flatten(21);
    EXPECT_FALSE(with_id(all, "thing1").empty());
    EXPECT_TRUE(with_id(all, "ROL_animation6").empty());
}

TEST(XuiScene, HiddenElementsAreLeftOut)
{
    EXPECT_TRUE(with_id(scene().flatten(0), "blade_top_face ").empty());
}

TEST(XuiScene, FiguresComeWithTheirPoints)
{
    const auto all = scene().flatten(21);
    int figures = 0;
    for (const Placed &p : all)
    {
        if (p.element->cls == "XuiFigure" && p.figure)
            ++figures;
    }
    EXPECT_GT(figures, 50);
}

std::vector<std::string> sounds(const char *from, const char *to, int extra = 0)
{
    return scene().sounds_between(scene().frame_of(from), scene().frame_of(to) + extra);
}

TEST(XuiScene, EachMoveStartsItsBladeSound)
{
    using V = std::vector<std::string>;
    EXPECT_EQ(sounds("2To3", "2To3End"), V{"dash_BladeSwitch_2.xma"});
    EXPECT_EQ(sounds("3To2", "3To2End"), V{"dash_BladeSwitch_2.xma"});
    EXPECT_EQ(sounds("1To2", "1To2End"), V{"dash_BladeSwitch_1.xma"});
    EXPECT_EQ(sounds("4To5", "4To5End"), V{"dash_BladeSwitch_4.xma"});
}

TEST(XuiScene, OpeningAndClosingStartTheSecondLevelSounds)
{
    using V = std::vector<std::string>;
    EXPECT_EQ(sounds("2Open", "2OpenEnd"), V{"dash_2ndLevelOpen.xma"});
    EXPECT_EQ(sounds("2Close", "2CloseEnd"), V{"dash_2ndLevelClose.xma"});
}

TEST(XuiScene, NoSoundStartsAtRest)
{
    EXPECT_TRUE(sounds("2To3End", "2To3End", 1).empty());
}

TEST(XuiScene, AGroupATimelineWidensStretchesWhatIsAnchoredInIt)
{
    // The open page's glass bands: the panel grows from 1174 to 1768 and the
    // bands, held to both its sides, must still cover the screen.
    const auto all = scene().flatten(scene().frame_of("2OpenEnd"));
    for (const char *id : {"glass_top", "glass_bottom"})
    {
        const auto bands = with_id(all, id);
        ASSERT_EQ(bands.size(), 1u) << id;
        const Placed &band = *bands[0];
        EXPECT_LE(band.to_screen.tx, 0.0f) << id;
        EXPECT_GE(band.to_screen.apply(number(band, "Width"), 0.0f)[0], 1120.0f) << id;
    }
}

TEST(XuiScene, AControlOfTheSkinIsLaidOutAtTheSizeAsked)
{
    const int normal = scene().frame_in("btn_1line_icon", "Normal");
    const int focus = scene().frame_in("btn_1line_icon", "loop");
    EXPECT_EQ(normal, 13);
    EXPECT_EQ(focus, 28);
    EXPECT_EQ(scene().frame_in("btn_1line_icon", "nope"), -1);
    EXPECT_EQ(scene().frame_in("nope", "Normal"), -1);
    // Drawn 330 wide, the row's two lines (421 of 420 in the skin) follow.
    const auto row = scene().flatten_visual("btn_1line_icon", 330.0f, 47.0f, focus);
    int lines = 0;
    for (const Placed &p : row)
    {
        if (p.figure && std::abs(number(p, "Width") - 331.0f) < 0.01f)
            ++lines;
    }
    EXPECT_EQ(lines, 2);
    EXPECT_TRUE(scene().flatten_visual("nope", 10.0f, 10.0f, 0).empty());
}

TEST(XuiScene, ARowsHighlightShowsOnlyWithTheFocus)
{
    const auto lit = [](const char *named)
    {
        const auto all = scene().flatten_visual("btn_1line_icon", 330.0f, 47.0f,
                                                scene().frame_in("btn_1line_icon", named));
        const auto found = with_id(all, "highlight");
        return found.empty() ? 0.0f : found[0]->opacity;
    };
    EXPECT_FLOAT_EQ(lit("Normal"), 0.0f);
    EXPECT_GT(lit("loop"), 0.9f);
}

TEST(XuiScene, APageShowsWhenItsBladeHasLanded)
{
    EXPECT_FLOAT_EQ(scene().shown("Tab2", scene().frame_of("1To2")), 0.0f);
    EXPECT_FLOAT_EQ(scene().shown("Tab2", scene().frame_of("1To2End")), 1.0f);
    EXPECT_FLOAT_EQ(scene().shown("Tab2", scene().frame_of("2To3End")), 0.0f);
    // The open page is shown in the same place, once the blade is open.
    EXPECT_FLOAT_EQ(scene().shown("Tab2", scene().frame_of("2Open")), 0.0f);
    EXPECT_FLOAT_EQ(scene().shown("Tab2", scene().frame_of("2OpenEnd")), 1.0f);
    EXPECT_FLOAT_EQ(scene().shown("nope", 0), 0.0f);
}

TEST(XuiScene, MissingFilesLeaveItUnloaded)
{
    Scene s;
    std::string error;
    EXPECT_FALSE(s.load("/nonexistent", &error));
    EXPECT_FALSE(s.loaded());
    EXPECT_TRUE(s.flatten(0).empty());
    EXPECT_EQ(s.frame_of("1To2End"), -1);
}

// NXE draws two buttons of its skin and nothing else of it.
TEST(XuiScene, ASkinAloneKeepsOnlyTheVisualsAskedFor)
{
    Scene skin;
    std::string error;
    ASSERT_TRUE(skin.load_skin(std::string(HUI_SOURCE_DIR) + "/assets/looks/nxe/skin.xur",
                               {"btn_MarketGray", "XuiButton"}, &error))
        << error;
    EXPECT_TRUE(skin.loaded());
    EXPECT_EQ(skin.frame_in("btn_MarketGray", "FocusLoop"), 19);
    EXPECT_EQ(skin.frame_in("XuiButton", "EndFocus"), 383);
    EXPECT_FALSE(skin.flatten_visual("btn_MarketGray", 415.0f, 47.0f, 19).empty());
    EXPECT_EQ(skin.frame_in("btn_VidStore", "Focus"), -1);
    EXPECT_FALSE(skin.load_skin("/nonexistent.xur", {"XuiButton"}, &error));
    EXPECT_FALSE(skin.loaded());
}

} // namespace
