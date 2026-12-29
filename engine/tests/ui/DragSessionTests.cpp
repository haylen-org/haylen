#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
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

    // Checks that the stall told as many ends of drags as expected, and what the last one told.
    void expectDragEnds(std::ptrdiff_t count, bool dropped) const {
        EXPECT_EQ(std::ranges::count(getEventNames(), "stall:dragEnd"), count);
        EXPECT_EQ(findLastEvent("dragEnd").value, (core::Json{{"type", "item"}, {"item", "apple"}, {"dropped", dropped}}));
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

// The row itself lies in the hand, by the point that the finger pressed, while its place stays faint in the list.
TEST_F(DragSessionTest, LiftsTheRowThatTheFingerHolds) {
    const math::Vec2 resting = findDrawnText(getUi(), "Apple").origin;
    carryToBasket();
    const math::Vec2 lifted = resting + getFirstRow("basket") - getFirstRow("stall");
    std::vector<math::Vec2> places;
    for (const DrawListPlayer::DrawnText& text : inspect(getUi()).texts) {
        if (text.content == "Apple") {
            places.push_back(text.origin);
        }
    }

    EXPECT_EQ(places, (std::vector<math::Vec2>{resting, lifted}));
}

// Nothing takes a row between the lists, so it goes back the way it came, at once for a person who asked the system for less motion.
TEST_F(DragSessionTest, GlidesBackWhatNothingTakes) {
    for (const bool reduced : {false, true}) {
        getFixture().device().setAccessibilitySettings({.reducedMotion = reduced});
        const math::Vec2 between = getFirstRow("basket") + math::Vec2{0.0F, 400.0F};
        touch(platform::Event::Type::TouchBegan, 1, getFirstRow("stall"));
        frames(static_cast<int>(getUi().getTheme().getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);
        touch(platform::Event::Type::TouchMoved, 1, between);
        frames(2);
        touch(platform::Event::Type::TouchEnded, 1, between);
        frames(4);
        EXPECT_FALSE(getUi().getDrag().isActive());
        EXPECT_EQ(getUi().getDrag().isReturning(), !reduced);

        frames(60);
        EXPECT_FALSE(getUi().getDrag().isReturning());
        EXPECT_EQ(countDrops(), 0U);
    }
}

// A node that waits near the end of an area scrolls it, and the finger keeps holding the node by the same point.
TEST_F(DragSessionTest, KeepsTheNodeInTheHandWhileTheAreaScrolls) {
    getUi().unmount(*gui);
    gui = mount(R"({"kind": "scroll", "id": "page", "height": 400, "children": [{"kind": "column", "gap": 0, "children": [{"kind": "card", "id": "letter", "height": 100, "draggable": true}, {"kind": "spacer", "id": "rest", "height": 3000}]}]})");
    frames(2);
    const math::Rect2D place = getBounds(*gui, "letter");
    const math::Vec2 grab = place.getCenter();
    touch(platform::Event::Type::TouchBegan, 1, grab);
    frames(static_cast<int>(getUi().getTheme().getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);

    const math::Vec2 end{grab.x, getBounds(*gui, "page").getBottom() - 4.0F};
    touch(platform::Event::Type::TouchMoved, 1, end);
    frames(30);
    ASSERT_LT(getBounds(*gui, "rest").y, place.getBottom() - 50.0F);
    EXPECT_NEAR(getBounds(*gui, "letter").getCenter().y, end.y, 20.0F);
}

// Escape puts the row back while the button of the mouse is still down, so the release drops nothing.
TEST_F(DragSessionTest, PutsBackWhatTheMouseDragsWithEscape) {
    pointer(platform::Event::Type::MouseMove, getFirstRow("stall"));
    frames();
    pointer(platform::Event::Type::MouseDown, getFirstRow("stall"));
    frames();
    pointer(platform::Event::Type::MouseMove, getFirstRow("basket"));
    frames(2);
    ASSERT_TRUE(getUi().getDrag().isDragged());

    key(input::Key::Escape);
    frames(2);
    EXPECT_FALSE(getUi().getDrag().isActive());
    pointer(platform::Event::Type::MouseUp, getFirstRow("basket"));
    frames(3);
    EXPECT_EQ(countDrops(), 0U);

    drag(getFirstRow("stall"), getFirstRow("basket"));
    frames();
    EXPECT_EQ(countDrops(), 1U);
}

// The source hears the end of every way once: a drop, a finger that the system takes, a row that the focus put back, a row that the mouse grabs again while it still glides back and a GUI that leaves with the row in the hand.
TEST_F(DragSessionTest, TellsTheSourceTheEndOfEachDragOnce) {
    gui->listen("stall", Component::Notice::DragEnd, true);
    carryToBasket();
    touch(platform::Event::Type::TouchEnded, 1, getFirstRow("basket"));
    frames(6);
    expectDragEnds(1, true);

    carryToBasket();
    touch(platform::Event::Type::TouchCancelled, 1, getFirstRow("basket"));
    frames(6);
    expectDragEnds(2, false);

    gui->command(getUi().getContext(), "stall", "focus", core::Json::object());
    frames(2);
    key(input::Key::Enter);
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());
    key(input::Key::Escape);
    frames(3);
    expectDragEnds(3, false);

    pointer(platform::Event::Type::MouseMove, getFirstRow("stall"));
    frames();
    pointer(platform::Event::Type::MouseDown, getFirstRow("stall"));
    frames();
    pointer(platform::Event::Type::MouseMove, getFirstRow("basket"));
    frames(2);
    key(input::Key::Escape);
    pointer(platform::Event::Type::MouseUp, getFirstRow("basket"));
    frames(2);
    expectDragEnds(4, false);
    ASSERT_TRUE(getUi().getDrag().isReturning());
    drag(getFirstRow("stall"), getFirstRow("basket"), 1);
    frames(6);
    expectDragEnds(5, true);

    carryToBasket();
    getUi().unmount(*gui);
    frames(3);
    expectDragEnds(6, false);
}

// A source that the app removes ends what the focus carries from it, so no target takes it later, and what glides back to it.
TEST_F(DragSessionTest, EndsWhatLeftASourceThatTheAppRemoves) {
    getUi().unmount(*gui);
    gui = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "desk", "children": [{"kind": "card", "id": "letter", "width": 120, "height": 80, "draggable": true}]}, {"kind": "card", "id": "mailbox", "width": 200, "height": 120, "accepts": ["item"]}]})");
    gui->listen("letter", Component::Notice::DragEnd, true);
    gui->listen("mailbox", Component::Notice::Drop, true);
    gui->command(getUi().getContext(), "letter", "focus", core::Json::object());
    frames(2);
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());

    gui->replaceChildren("desk", core::Json::array());
    EXPECT_FALSE(getUi().getDrag().isActive());
    gui->command(getUi().getContext(), "mailbox", "focus", core::Json::object());
    frames(2);
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(std::ranges::count(getEventNames(), "letter:dragEnd"), 1);
    EXPECT_EQ(findLastEvent("dragEnd").value.at("dropped"), false);
    EXPECT_EQ(std::ranges::count(getEventNames(), "mailbox:drop"), 0);

    // A node built again under the same id takes over what glides back, and none is left to hold it once the node goes.
    const core::Json letter = core::Json::parse(R"([{"kind": "card", "id": "letter", "width": 120, "height": 80, "draggable": true}])");
    gui->replaceChildren("desk", letter);
    frames(2);
    const math::Vec2 place = getBounds(*gui, "letter").getCenter();
    drag(place, place + math::Vec2{600.0F, 0.0F});
    ASSERT_TRUE(getUi().getDrag().isReturning());
    gui->replaceChildren("desk", letter);
    EXPECT_TRUE(getUi().getDrag().isReturning());
    gui->replaceChildren("desk", core::Json::array());
    EXPECT_FALSE(getUi().getDrag().isReturning());
}

// The pointer of the screen alone moves what it drags, whatever the pointers of a surface that shows beside it do.
TEST_F(DragSessionTest, DropsOnTheScreenWhileASurfaceShows) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    getUi().mount(getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Panel"})"), Placement::Screen), {.surface = surface.get()});
    frames(2);

    carryToBasket();
    touch(platform::Event::Type::TouchEnded, 1, getFirstRow("basket"));
    frames(3);
    EXPECT_EQ(countDrops(), 1U);
}

} // namespace haylen::ui
