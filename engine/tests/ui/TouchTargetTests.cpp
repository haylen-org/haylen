#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "runtime/headless/Device.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// Buttons of a quarter of the touch target of the system, whose areas for a finger reach three eighths of it past each edge.
class TouchTargetTest : public ::testing::Test, public test::UiFixture {
  protected:
    TouchTargetTest() {
        frames();
        target = getUi().getContext().getTouchTarget();
        side = target * 0.25F;
        reach = target * 0.375F;
    }

    // A small button at a place of the design, with keys of its own before the brace that ends it.
    [[nodiscard]] std::string makeButton(const std::string& id, float left, float top, const std::string& keys = {}) const {
        const core::Json inset{{"left", left}, {"top", top}};
        return R"({"kind": "button", "id": ")" + id + R"(", "position": "absolute", "minWidth": 0, "minHeight": 0, "style": {"padding": 0}, "width": )" + std::to_string(side) + R"(, "height": )" + std::to_string(side) + R"(, "inset": )" + inset.dump() + keys + "}";
    }

    void tap(math::Vec2 point) {
        clearEvents();
        touch(platform::Event::Type::TouchBegan, 1, point);
        frames(2);
        touch(platform::Event::Type::TouchEnded, 1, point);
        frames(3);
    }

    [[nodiscard]] static math::Vec2 besideRight(const math::Rect2D& bounds, float distance) {
        return {bounds.getRight() + distance, bounds.getCenter().y};
    }

    float target = 0.0F;
    float side = 0.0F;
    float reach = 0.0F;
};

TEST_F(TouchTargetTest, GivesAFingerTheAreaThatTheSystemAsksForAndTheMouseWhatShows) {
    auto gui = mount(R"({"kind": "column", "width": 800, "height": 600, "children": [)" + makeButton("pause", 300.0F, 300.0F) + "]}");
    frames(2);
    const math::Rect2D bounds = getBounds(*gui, "pause");
    ASSERT_FLOAT_EQ(bounds.width, side);

    tap(besideRight(bounds, reach * 0.9F));
    EXPECT_EQ(countEvents("pause:click"), 1U);
    tap(besideRight(bounds, reach * 1.1F));
    EXPECT_EQ(countEvents("pause:click"), 0U);

    clearEvents();
    click(besideRight(bounds, reach * 0.1F));
    EXPECT_EQ(countEvents("pause:click"), 0U);
    click(bounds.getCenter());
    EXPECT_EQ(countEvents("pause:click"), 1U);
}

TEST_F(TouchTargetTest, TakesTheSizeOfTheSystem) {
    getFixture().device().setSystemInfo({.os = platform::SystemInfo::Os::Android, .deviceKind = platform::SystemInfo::DeviceKind::Phone, .touchTarget = 48.0F});
    getFixture().restart();
    frames(2);
    EXPECT_FLOAT_EQ(getUi().getContext().getTouchTarget() * getUi().getBackend().getPointsPerUnit(), 48.0F);
}

// Two small buttons share the space between them, and a button under the finger keeps it from a small one beside it.
TEST_F(TouchTargetTest, PressesTheNearestOfTwoButtons) {
    const float gap = side;
    const std::string wide = R"({"kind": "button", "id": "wide", "text": "Wide", "position": "absolute", "width": 300, "height": 200, "inset": {"left": 300, "top": )" + std::to_string(100.0F + side + 1.0F) + "}}";
    auto gui = mount(R"({"kind": "column", "width": 800, "height": 600, "children": [)" + wide + "," + makeButton("left", 300.0F, 100.0F) + "," + makeButton("right", 300.0F + side + gap, 100.0F) + "]}");
    frames(2);
    const math::Rect2D left = getBounds(*gui, "left");
    tap(besideRight(left, gap * 0.4F));
    EXPECT_EQ(countEvents("left:click"), 1U);
    EXPECT_EQ(countEvents("right:click"), 0U);

    tap(besideRight(left, gap * 0.6F));
    EXPECT_EQ(countEvents("left:click"), 0U);
    EXPECT_EQ(countEvents("right:click"), 1U);

    tap({left.getCenter().x, getBounds(*gui, "wide").y + 1.0F});
    EXPECT_EQ(countEvents("left:click"), 0U);
    EXPECT_EQ(countEvents("wide:click"), 1U);
}

// The game under a button leaves the button its area, while a panel that covers the area keeps the finger.
TEST_F(TouchTargetTest, ReachesOverThePlayAreaButNotUnderAPanel) {
    const std::string stage = R"({"kind": "playArea", "id": "stage", "position": "absolute", "width": 800, "height": 600, "inset": {"left": 0, "top": 0}})";
    const std::string panel = R"({"kind": "panel", "id": "panel", "position": "absolute", "width": 300, "height": 200, "inset": {"left": )" + std::to_string(100.0F + side) + R"(, "top": 60}})";
    auto gui = mount(R"({"kind": "column", "width": 800, "height": 600, "children": [)" + stage + "," + makeButton("pause", 600.0F, 100.0F) + "," + makeButton("covered", 100.0F, 100.0F) + "," + panel + "]}");
    frames(2);
    tap(besideRight(getBounds(*gui, "pause"), reach * 0.5F));
    EXPECT_EQ(countEvents("pause:click"), 1U);
    tap(besideRight(getBounds(*gui, "covered"), reach * 0.5F));
    EXPECT_EQ(countEvents("covered:click"), 0U);
}

TEST_F(TouchTargetTest, FollowsTheThemeAndTheNode) {
    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({"name": "tight", "metrics": {"touchTarget": 0}})"), "theme.json"));
    getUi().setTheme("tight");
    frames(2);
    auto gui = mount(R"({"kind": "column", "width": 800, "height": 600, "children": [)" + makeButton("tight", 100.0F, 100.0F) + "," + makeButton("wide", 500.0F, 100.0F, R"(, "touchTarget": )" + std::to_string(target)) + "]}");
    frames(2);
    tap(besideRight(getBounds(*gui, "tight"), reach * 0.5F));
    EXPECT_EQ(countEvents("tight:click"), 0U);
    tap(besideRight(getBounds(*gui, "wide"), reach * 0.5F));
    EXPECT_EQ(countEvents("wide:click"), 1U);
}

} // namespace haylen::ui
