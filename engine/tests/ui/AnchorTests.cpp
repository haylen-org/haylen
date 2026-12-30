#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/headless/Device.hpp"
#include "support/DrawingScene.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class AnchorTest : public ::testing::Test, public test::UiFixture {
  protected:
    AnchorTest() {
        getFixture().device().setSafeAreaInsets({.left = 100.0F, .top = 50.0F, .right = 80.0F, .bottom = 40.0F});
        frames();
    }
};

TEST_F(AnchorTest, AnchorsNodesToTheSafeAreaOrTheScreenOutsideTheLayout) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "label", "id": "title", "text": "Title"},
        {"kind": "button", "id": "pause", "text": "Pause", "width": 120, "height": 60, "anchor": "topRight", "margin": 10},
        {"kind": "button", "id": "map", "text": "Map", "width": 200, "height": 80, "anchor": "bottomLeft", "anchorTo": "screen"},
        {"kind": "button", "id": "middle", "text": "Middle", "width": 300, "height": 100, "anchor": "center"},
        {"kind": "panel", "id": "bar", "height": 90, "anchor": "stretchBottom", "margin": [0, 20]}
    ]})", Placement::Safe);
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "title").getMin(), math::Vec2(100.0F, 50.0F));
    EXPECT_EQ(getBounds(*gui, "pause"), (math::Rect2D{1920.0F - 80.0F - 10.0F - 120.0F, 60.0F, 120.0F, 60.0F}));
    EXPECT_EQ(getBounds(*gui, "map"), (math::Rect2D{0.0F, 1000.0F, 200.0F, 80.0F}));
    EXPECT_EQ(getBounds(*gui, "middle"), (math::Rect2D{100.0F + (1740.0F - 300.0F) / 2.0F, 50.0F + (990.0F - 100.0F) / 2.0F, 300.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "bar"), (math::Rect2D{120.0F, 1040.0F - 90.0F, 1700.0F, 90.0F}));

    // A new safe area moves every anchored node with it, and the anchor `none` puts a node back in the layout, where its margin keeps it away from the node above at a whole unit.
    getFixture().device().setSafeAreaInsets({.left = 0.0F, .top = 0.0F, .right = 0.0F, .bottom = 0.0F});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "pause").getMin(), math::Vec2(1920.0F - 10.0F - 120.0F, 10.0F));
    gui->set("pause", {{"anchor", "none"}});
    frames();
    EXPECT_EQ(getBounds(*gui, "pause").y, std::round(getBounds(*gui, "title").getBottom() + getUi().getTheme().getMetric(Theme::Metric::ItemSpacing) + 10.0F));
    EXPECT_THROW(gui->set("pause", {{"anchor", "corner"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("pause", {{"anchorTo", "window"}}), std::invalid_argument);
}

// A node anchored to its parent sits against the bounds of its parent, such as touch controls in the corners of a play area that moves with the layout.
TEST_F(AnchorTest, AnchorsNodesToTheirParent) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 0, "gap": 0, "children": [
        {"kind": "spacer", "width": 300},
        {"kind": "stack", "id": "area", "grow": 1, "height": 600, "align": "start", "children": [
            {"kind": "playArea", "align": "stretch"},
            {"kind": "button", "id": "stick", "text": "Stick", "width": 200, "height": 200, "anchor": "bottomLeft", "anchorTo": "parent", "margin": 24},
            {"kind": "button", "id": "jump", "text": "Jump", "width": 120, "height": 120, "anchor": "bottomRight", "anchorTo": "parent", "margin": 24}
        ]}
    ]})", Placement::Screen);
    // clang-format on
    const math::Rect2D area = getBounds(*gui, "area");
    EXPECT_EQ(area, (math::Rect2D{300.0F, 0.0F, 1620.0F, 600.0F}));
    EXPECT_EQ(getBounds(*gui, "stick"), (math::Rect2D{324.0F, 600.0F - 24.0F - 200.0F, 200.0F, 200.0F}));
    EXPECT_EQ(getBounds(*gui, "jump"), (math::Rect2D{1920.0F - 24.0F - 120.0F, 600.0F - 24.0F - 120.0F, 120.0F, 120.0F}));

    gui->set("area", {{"height", 400}});
    frames();
    EXPECT_EQ(getBounds(*gui, "stick").getBottom(), 400.0F - 24.0F);
    EXPECT_THROW(gui->set("jump", {{"anchorTo", "window"}}), std::invalid_argument);
}

TEST_F(AnchorTest, AnchorsTheRootOfAGui) {
    auto gui = mount(R"({"kind": "panel", "id": "hud", "width": 400, "height": 100, "anchor": "top", "anchorTo": "screen", "margin": [16, 0]})", Placement::Safe);
    EXPECT_EQ(getBounds(*gui, "hud"), (math::Rect2D{760.0F, 16.0F, 400.0F, 100.0F}));

    auto stretched = mount(R"({"kind": "panel", "id": "side", "width": 300, "anchor": "stretchLeft"})", Placement::Screen);
    EXPECT_EQ(getBounds(*stretched, "side"), (math::Rect2D{100.0F, 50.0F, 300.0F, 990.0F}));
}

TEST_F(AnchorTest, MovesAnchoredNodesOutOfTheEdgesThatNativeOverlaysReserve) {
    auto gui = mount(R"({"kind": "button", "id": "buy", "text": "Buy", "width": 200, "height": 80, "anchor": "bottom"})", Placement::Safe);
    EXPECT_EQ(getBounds(*gui, "buy").getBottom(), 1040.0F);

    // A banner reserves the bottom edge, and the node anchored to the safe area moves above it until the banner goes.
    getFixture().device().getNativeOverlays().reserveInsets("banner", {.bottom = 150.0F});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "buy").getBottom(), 930.0F);
    getFixture().device().getNativeOverlays().releaseInsets("banner");
    frames(2);
    EXPECT_EQ(getBounds(*gui, "buy").getBottom(), 1040.0F);
}

TEST_F(AnchorTest, SimulatesTheSafeAreaOfDevices) {
    const platform::SafeAreaSimulation island = platform::SafeAreaSimulation::fromJson("iphoneDynamicIsland");
    const math::Insets landscape = island.getInsets({1920.0F, 1080.0F}, 2.0F);
    EXPECT_NEAR(landscape.left, 59.0F * 1920.0F / 852.0F, 0.01F);
    EXPECT_NEAR(landscape.bottom, 21.0F * 1080.0F / 393.0F, 0.01F);
    EXPECT_EQ(landscape.top, 0.0F);
    const math::Insets portrait = island.getInsets({1080.0F, 1920.0F}, 2.0F);
    EXPECT_NEAR(portrait.top, 59.0F * 1920.0F / 852.0F, 0.01F);
    EXPECT_EQ(portrait.left, 0.0F);
    EXPECT_EQ(island.toJson(), "iphoneDynamicIsland");

    const platform::SafeAreaSimulation points = platform::SafeAreaSimulation::fromJson(core::Json::array({10, 20}));
    EXPECT_EQ(points.getInsets({800.0F, 600.0F}, 2.0F), (math::Insets{.left = 40.0F, .top = 20.0F, .right = 40.0F, .bottom = 20.0F}));
    EXPECT_EQ(points.toJson(), core::Json::array({10.0F, 20.0F, 10.0F, 20.0F}));
    EXPECT_THROW(static_cast<void>(platform::SafeAreaSimulation::fromJson("phone")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(platform::SafeAreaSimulation::fromJson(core::Json::array({1, 2, 3}))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(platform::SafeAreaSimulation::fromJson(-4)), std::invalid_argument);

    // The simulation replaces the safe area of the device until it is cleared.
    getEngine().setSafeAreaSimulation(platform::SafeAreaSimulation::fromJson("television"));
    frames();
    EXPECT_EQ(getEngine().getService<graphics::Viewport>().getSafeRect(), (math::Rect2D{80.0F, 60.0F, 1760.0F, 960.0F}));
    getEngine().setSafeAreaSimulation(std::nullopt);
    frames();
    EXPECT_EQ(getEngine().getService<graphics::Viewport>().getSafeRect(), (math::Rect2D{100.0F, 50.0F, 1740.0F, 990.0F}));
}

// A safe area that the frame changes after the UI began it, as a scene does that simulates a device as it starts, places the anchored nodes in that same frame, so nothing moves a frame later.
TEST_F(AnchorTest, LaysOutTheSafeAreaThatTheFrameChangedBeforeItsGuisDrew) {
    auto gui = mount(R"({"kind": "button", "id": "pause", "text": "Pause", "width": 120, "height": 60, "anchor": "topLeft"})", Placement::Safe);
    frames();
    ASSERT_EQ(getBounds(*gui, "pause").getMin(), math::Vec2(100.0F, 50.0F));

    // clang-format off
    getEngine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine& engine) {
        engine.setSafeAreaSimulation(platform::SafeAreaSimulation::fromJson("television"));
    }));
    // clang-format on
    const math::Rect2D television{80.0F, 60.0F, 1760.0F, 960.0F};
    for (int frame = 0; frame < 4 && getEngine().getService<graphics::Viewport>().getSafeRect() != television; ++frame) {
        frames();
    }

    ASSERT_EQ(getEngine().getService<graphics::Viewport>().getSafeRect(), television);
    EXPECT_EQ(getBounds(*gui, "pause").getMin(), math::Vec2(80.0F, 60.0F));
}

// The overlay of the safe area writes its insets in a band outside the safe area, where they cover no interface.
TEST_F(AnchorTest, WritesTheInsetsOfTheSafeAreaOutsideIt) {
    auto gui = mount(R"({"kind": "button", "id": "back", "text": "Back", "anchor": "topLeft"})", Placement::Safe);
    getUi().setSafeAreaVisible(true);
    frames(2);
    const math::Rect2D safe = getEngine().getService<graphics::Viewport>().getSafeRect().translated(-getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
    const DrawListPlayer::Drawn drawn = getUi().getBackend().inspect();
    const auto label = std::ranges::find_if(drawn.texts, [](const DrawListPlayer::DrawnText& text) { return text.content.starts_with("Safe area"); });
    ASSERT_NE(label, drawn.texts.end());
    EXPECT_EQ(label->style.color, getUi().getTheme().getColor(Theme::Color::Warning));
    EXPECT_FALSE(safe.inset({4.0F, 4.0F, 4.0F, 4.0F}).contains(label->origin));
    EXPECT_FALSE(getBounds(*gui, "back").isEmpty());
}

// A window stays inside the safe area wherever the app asks to place it, and floats on a shadow deeper than that of a card.
TEST_F(AnchorTest, KeepsWindowsInsideTheSafeAreaOnADeepShadow) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "window", "id": "bag", "title": "Bag", "x": 1800, "y": 0, "width": 400, "height": 300}]})", Placement::Screen);
    frames(2);
    const math::Rect2D safe = getEngine().getService<graphics::Viewport>().getSafeRect().translated(-getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
    const math::Rect2D window = getBounds(*gui, "bag");
    EXPECT_EQ(window.getRight(), safe.getRight());
    EXPECT_EQ(window.y, safe.y);

    const float shadow = getUi().getTheme().getMetric(Theme::Metric::ShadowSize);
    float deepest = 0.0F;
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    for (const graphics2d::DrawList2D::Box& box : drawn.boxes) {
        for (const graphics2d::Box2D::Shadow& cast : box.box.shadows) {
            deepest = std::max(deepest, cast.blur);
        }
    }

    EXPECT_GT(deepest, shadow);
}

} // namespace haylen::ui
