#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/RecordedEvent.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class DragSessionTest : public ::testing::Test, public test::UiFixture {
  protected:
    void SetUp() override {
        // clang-format off
        gui = mount(R"({"kind": "row", "gap": 40, "children": [
            {"kind": "list", "id": "stall", "width": 200, "draggable": true, "items": [{"id": "apple", "text": "Apple"}, {"id": "pear", "text": "Pear"}]},
            {"kind": "list", "id": "basket", "width": 200, "draggable": true, "items": [{"id": "plum", "text": "Plum"}]}
        ]})");
        // clang-format on
        frames(2);
    }

    // The middle of the first row of a list.
    [[nodiscard]] math::Vec2 getFirstRow(const std::string& id) {
        const math::Rect2D& list = getBounds(*gui, id);
        return {list.getCenter().x, list.y + getUi().getTheme().getMetric(Theme::Metric::ListRowHeight) * 0.5F};
    }

    // A finger picks the first row of the stall up with a long press and takes it over the basket.
    void carryToBasket() {
        touch(platform::Event::Type::TouchBegan, 1, getFirstRow("stall"));
        frames(static_cast<int>(getUi().getTheme().getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);
        touch(platform::Event::Type::TouchMoved, 1, getFirstRow("basket"));
        frames(2);
    }

    [[nodiscard]] std::size_t countDrops() const {
        return static_cast<std::size_t>(std::ranges::count(getEventNames(), "basket:drop"));
    }

    std::shared_ptr<Gui> gui;
};

// A gesture of the system, such as the swipe that goes home, takes the finger away, so the row goes back to its list, and the next drag drops as ever.
TEST_F(DragSessionTest, DropsNothingWhenTheSystemTakesTheFinger) {
    carryToBasket();
    ASSERT_TRUE(getUi().getDrag().isDragged());
    touch(platform::Event::Type::TouchCancelled, 1, getFirstRow("basket"));
    frames(3);
    EXPECT_FALSE(getUi().getDrag().isActive());
    EXPECT_EQ(countDrops(), 0U);

    carryToBasket();
    touch(platform::Event::Type::TouchEnded, 1, getFirstRow("basket"));
    frames(3);
    EXPECT_EQ(countDrops(), 1U);
}

// The button of the mouse goes up over another window, which the app may never hear.
TEST_F(DragSessionTest, DropsNothingWhenTheWindowLosesTheFocus) {
    pointer(platform::Event::Type::MouseMove, getFirstRow("stall"));
    frames();
    pointer(platform::Event::Type::MouseDown, getFirstRow("stall"));
    frames();
    pointer(platform::Event::Type::MouseMove, getFirstRow("basket"));
    frames(2);
    ASSERT_TRUE(getUi().getDrag().isDragged());

    getEngine().handleEvent({.type = platform::Event::Type::FocusLost});
    frames(3);
    EXPECT_FALSE(getUi().getDrag().isActive());

    pointer(platform::Event::Type::MouseUp, getFirstRow("basket"));
    frames(3);
    EXPECT_EQ(countDrops(), 0U);
}

// The pointer of the screen alone moves what it drags, whatever the pointers of a surface that shows beside it do.
TEST_F(DragSessionTest, DropsOnTheScreenWhileASurfaceShows) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    getUi().mount(getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Panel"})"), Placement::Screen), *surface);
    frames(2);

    carryToBasket();
    touch(platform::Event::Type::TouchEnded, 1, getFirstRow("basket"));
    frames(3);
    EXPECT_EQ(countDrops(), 1U);
}

} // namespace haylen::ui
