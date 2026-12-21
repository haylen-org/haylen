#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// The engine of a phone, whose pointer is a finger.
class SplitterTouchTest : public ::testing::Test, public test::UiFixture {
  protected:
    SplitterTouchTest() : UiFixture(startPhone()) {}

  private:
    [[nodiscard]] static std::unique_ptr<test::EngineFixture> startPhone() {
        auto fixture = std::make_unique<test::EngineFixture>();
        fixture->device().setSystemInfo({.os = platform::SystemInfo::Os::Android, .deviceKind = platform::SystemInfo::DeviceKind::Phone});
        fixture->restart();
        return fixture;
    }
};

// A finger beside the line of a handle, within a touch target, takes the focus and drags the handle instead of pressing the pane under it.
TEST_F(SplitterTouchTest, TakesAFingerAcrossATouchTarget) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "splitter", "id": "split", "width": 420, "height": 100, "children": [
        {"kind": "spacer", "id": "a"}, {"kind": "button", "id": "b", "text": "Middle"}, {"kind": "spacer", "id": "c"}
    ]}]})");
    // clang-format on
    frames(2);
    const math::Rect2D& first = getBounds(*gui, "a");
    const float beside = getMetric(Theme::Metric::SplitterSize) * 0.5F + getMetric(Theme::Metric::ControlHeight) * 0.3F;
    const math::Vec2 finger{first.getRight() + beside, first.getCenter().y};
    ASSERT_TRUE(getBounds(*gui, "b").contains(finger));

    const math::Vec2 moved = finger + math::Vec2{40.0F, 0.0F};
    touch(platform::Event::Type::TouchBegan, 1, finger);
    frames();
    touch(platform::Event::Type::TouchMoved, 1, moved);
    frames();
    touch(platform::Event::Type::TouchEnded, 1, moved);
    frames(2);
    EXPECT_EQ(getBounds(*gui, "a").width, 173.0F);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"split:focus", "split:resize"}));
}

} // namespace haylen::ui
