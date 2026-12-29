#include <gtest/gtest.h>

#include <optional>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TurnScreenClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

// A system that turns and resizes the window whatever orientations the app takes, as iPadOS does, gives an app of one orientation windows of the other shape, where the engine keeps its whole design and asks the person to turn the device while the window fills the screen.
class WindowShapeTest : public ::testing::Test {
  protected:
    static constexpr math::Vec2 kWide{1920.0F, 1080.0F};
    static constexpr math::Vec2 kTall{1080.0F, 1920.0F};

    void frame(math::Vec2 size) {
        fixture.device().resize(size);
        fixture.frames(1);
    }

    [[nodiscard]] const graphics::Viewport& viewport() {
        return fixture.engine().getService<graphics::Viewport>();
    }

    [[nodiscard]] const std::optional<platform::TurnScreenClient::Request>& turnScreen() {
        return fixture.device().getTurnScreen();
    }

    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Shapes", "identifier": "com.haylen.app.shapes", "orientation": "landscape", "splash": {"background": "#203040", "darkBackground": "#000000"}, "design": {"width": 1920, "height": 1080, "scaling": "expand"}})"}}};
};

TEST_F(WindowShapeTest, FitsTheWholeDesignIntoAWindowOfTheOtherShape) {
    fixture.device().setWindowShapeFree(true);
    fixture.device().setWindowFillingScreen(false);

    frame(kTall);
    EXPECT_EQ(viewport().getScaling(), viewport::ScalingPolicy::Fit);
    EXPECT_EQ(viewport().getVisibleRect(), (math::Rect2D{0.0F, 0.0F, 1920.0F, 1080.0F}));
    EXPECT_EQ(viewport().getPixelRect().width, kTall.x);
    EXPECT_LT(viewport().getPixelRect().height, kTall.y);
    EXPECT_FALSE(turnScreen().has_value()) << "A window that the person can resize takes the shape of the app without a turn of the device.";

    frame(kWide);
    EXPECT_EQ(viewport().getScaling(), viewport::ScalingPolicy::Expand);
}

TEST_F(WindowShapeTest, AsksToTurnTheDeviceWhileAWindowOfTheOtherShapeFillsTheScreen) {
    fixture.device().setWindowShapeFree(true);

    frame(kTall);
    ASSERT_TRUE(turnScreen().has_value());
    EXPECT_EQ(turnScreen()->orientation, platform::DeviceScreenClient::Orientation::Landscape);
    EXPECT_EQ(turnScreen()->background, math::Color::fromHex(0xFF203040U));
    EXPECT_EQ(turnScreen()->darkBackground, math::Color::fromHex(0xFF000000U));
    EXPECT_EQ(viewport().getScaling(), viewport::ScalingPolicy::Fit) << "The app lays out under the turn screen as it shows once the window turns.";

    frame(kWide);
    EXPECT_FALSE(turnScreen().has_value());

    frame(kTall);
    ASSERT_TRUE(turnScreen().has_value());
    fixture.restart();
    EXPECT_FALSE(turnScreen().has_value()) << "An app that stops takes its turn screen with it.";
    fixture.frames(1);
    EXPECT_TRUE(turnScreen().has_value()) << "The app that starts in the window shows the turn screen again.";
}

TEST_F(WindowShapeTest, KeepsTheLayoutWhereTheWindowTakesTheOrientationOfTheApp) {
    frame(kTall);
    EXPECT_EQ(viewport().getScaling(), viewport::ScalingPolicy::Expand) << "A window that takes the orientations of the app has the shape of the other one only while it turns.";
    EXPECT_FALSE(turnScreen().has_value());
}

TEST(WindowShapeSplashTest, TurnsTheScreenOfAnAppWithoutADarkBackgroundOnItsBackground) {
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Shapes", "identifier": "com.haylen.app.shapes", "orientation": "portrait", "splash": {"background": "#203040"}})"}}};
    fixture.device().setWindowShapeFree(true);
    fixture.device().resize({1920.0F, 1080.0F});
    fixture.frames(1);

    const std::optional<platform::TurnScreenClient::Request>& shown = fixture.device().getTurnScreen();
    ASSERT_TRUE(shown.has_value());
    EXPECT_EQ(shown->orientation, platform::DeviceScreenClient::Orientation::Portrait);
    EXPECT_EQ(shown->darkBackground, math::Color::fromHex(0xFF203040U));
}

TEST(WindowShapeAnyTest, LaysAnAppOfAnyOrientationOutInEveryWindow) {
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Shapes", "identifier": "com.haylen.app.shapes", "orientation": "any", "design": {"width": 1920, "height": 1080, "scaling": "expand"}})"}}};
    fixture.device().setWindowShapeFree(true);
    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);

    EXPECT_EQ(fixture.engine().getService<graphics::Viewport>().getScaling(), viewport::ScalingPolicy::Expand);
    EXPECT_EQ(fixture.engine().getService<graphics::Viewport>().getDesignSize(), (math::Vec2{1080.0F, 1920.0F}));
    EXPECT_FALSE(fixture.device().getTurnScreen().has_value());
}

} // namespace haylen::core
