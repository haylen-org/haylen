#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ScrollArbiterTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A frame time long enough for a gesture of the wheel to end and for every motion to settle.
    static constexpr int kRest = 60;

    // A vertical page with a horizontal strip wider than the page, and content around it that makes the page scroll.
    std::shared_ptr<Gui> mountPage() {
        // clang-format off
        return mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "gap": 0, "children": [
            {"kind": "spacer", "height": 200},
            {"kind": "scroll", "id": "strip", "axis": "horizontal", "width": 500, "height": 150, "children": [{"kind": "row", "id": "covers", "children": [{"kind": "spacer", "width": 1500, "height": 100}]}]},
            {"kind": "spacer", "height": 1500}
        ]}]})");
        // clang-format on
    }

    // Sends a trackpad scroll over a point and runs a frame.
    void trackpad(math::Vec2 point, math::Vec2 scroll) {
        wheel(point, scroll.y, scroll.x, true);
    }

    // Sends the scroll of a trackpad that reports the phases of its gestures over a point and runs a frame.
    void phased(math::Vec2 point, math::Vec2 scroll, platform::Event::ScrollPhase value) {
        pointer(platform::Event::Type::MouseMove, point);
        platform::Event event;
        event.type = platform::Event::Type::MouseScroll;
        event.scroll = scroll;
        event.preciseScroll = true;
        event.scrollPhase = value;
        getFixture().handleEvent(event);
        frames();
    }

    // Sends the scroll of a trackpad that reports the phases of its gestures over a point, up and down, and runs a frame.
    void phase(math::Vec2 point, float scroll, platform::Event::ScrollPhase value) {
        phased(point, {0.0F, scroll}, value);
    }

    // Sends the sideways scroll of a trackpad that reports the phases of its gestures over a point and runs a frame.
    void sideways(math::Vec2 point, float scroll, platform::Event::ScrollPhase value) {
        phased(point, {scroll, 0.0F}, value);
    }

    // A page holding a draggable list of rows taller than the page.
    std::shared_ptr<Gui> mountDraggableList() {
        std::string items;
        for (int index = 1; index <= 40; ++index) {
            items += (index > 1 ? ", " : "") + std::string(R"({"id": "r)") + std::to_string(index) + R"(", "text": "Row )" + std::to_string(index) + R"("})";
        }

        return mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 360, "children": [{"kind": "list", "id": "rows", "draggable": true, "items": [)" + items + "]}]}");
    }

    // Lands a finger, moves it in steps and holds it still, so the content rests where the finger left it and flings no farther once it lifts.
    void dragAndRest(std::uint64_t finger, math::Vec2 from, math::Vec2 to) {
        touch(platform::Event::Type::TouchBegan, finger, from);
        frames();
        for (int step = 1; step <= 5; ++step) {
            touch(platform::Event::Type::TouchMoved, finger, from + (to - from) * (static_cast<float>(step) / 5.0F));
            frames();
        }

        frames(kRest);
    }

    // A page taller than its view that bounces at its ends, since a trackpad stops at them by default on the systems that do the same.
    std::shared_ptr<Gui> mountLongPage() {
        return mount(R"({"kind": "scroll", "id": "page", "scrollPhysics": "bounce", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 4000}]}]})");
    }
};

TEST_F(ScrollArbiterTest, AVerticalGestureOverAHorizontalAreaScrollsTheVerticalAreaAroundIt) {
    auto gui = mountPage();
    const float top = getBounds(*gui, "strip").y;
    const float left = getBounds(*gui, "covers").x;

    // A trackpad that moves up and down over the strip scrolls the page, and the strip keeps its place along its axis.
    trackpad(getBounds(*gui, "strip").getCenter(), {0.0F, -40.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "strip").y, top - 40.0F, 0.5F);
    EXPECT_EQ(getBounds(*gui, "covers").x, left);

    // A sideways gesture over the strip scrolls only the strip.
    const float scrolledTop = getBounds(*gui, "strip").y;
    trackpad(getBounds(*gui, "strip").getCenter(), {-40.0F, 0.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "covers").x, left - 40.0F, 0.5F);
    EXPECT_EQ(getBounds(*gui, "strip").y, scrolledTop);

    // The wheel of a mouse turns up and down, so it scrolls the page too.
    wheel(getBounds(*gui, "strip").getCenter(), -1.0F);
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "strip").y, scrolledTop - 64.0F, 0.5F);
    EXPECT_NEAR(getBounds(*gui, "covers").x, left - 40.0F, 0.5F);
}

// The crown or the bezel of a watch scrolls the vertical area at the center of the window as steps of a wheel, forward while it turns clockwise, since a watch has no pointer.
TEST_F(ScrollArbiterTest, TheRotaryInputScrollsTheAreaAtTheCenterOfTheWindow) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 3000, "height": 2000, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 6000}]}]})");
    frames();
    const float top = getBounds(*gui, "content").y;

    getEngine().handleEvent({.type = platform::Event::Type::Rotary, .rotation = 1.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "content").y, top - 64.0F, 0.5F);

    getEngine().handleEvent({.type = platform::Event::Type::Rotary, .rotation = -1.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "content").y, top, 0.5F);
}

TEST_F(ScrollArbiterTest, AGestureKeepsTheAxisItStartsAlong) {
    using Phase = platform::Event::ScrollPhase;
    auto gui = mountPage();
    const math::Vec2 inside = getBounds(*gui, "strip").getCenter();
    const float top = getBounds(*gui, "strip").y;
    const float left = getBounds(*gui, "covers").x;

    // A gesture that starts mostly up and down stays with the page while its fingers stay on the trackpad, also when it drifts sideways later.
    phased(inside, {}, Phase::Began);
    phased(inside, {-6.0F, -30.0F}, Phase::Changed);
    phased(inside, {-40.0F, -2.0F}, Phase::Changed);
    phased(inside, {-40.0F, 0.0F}, Phase::Changed);
    phased(inside, {}, Phase::Ended);
    frames(kRest);
    EXPECT_LT(getBounds(*gui, "strip").y, top - 20.0F);
    EXPECT_EQ(getBounds(*gui, "covers").x, left);

    // A wheel without phases keeps its axis while it wavers across it a little.
    const float scrolledTop = getBounds(*gui, "strip").y;
    trackpad(inside, {-4.0F, -30.0F});
    trackpad(inside, {-6.0F, -2.0F});
    trackpad(inside, {-5.0F, -20.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "strip").y, scrolledTop - 52.0F, 0.5F);
    EXPECT_EQ(getBounds(*gui, "covers").x, left);
}

// A wheel without phases, such as a trackpad in a browser, cannot tell a new gesture from one that turns. So a vertical swipe right after a sideways one over a strip scrolls the page around it while the pointer rests, even while the momentum of the sideways swipe still arrives.
TEST_F(ScrollArbiterTest, AWheelWithoutPhasesThatTurnsToTheOtherAxisScrollsTheAreaAlongIt) {
    auto gui = mountPage();
    const math::Vec2 inside = getBounds(*gui, "strip").getCenter();
    const float top = getBounds(*gui, "strip").y;
    const float left = getBounds(*gui, "covers").x;
    trackpad(inside, {-30.0F, 0.0F});
    trackpad(inside, {-10.0F, -1.0F});
    trackpad(inside, {-2.0F, 0.0F});
    trackpad(inside, {0.0F, -20.0F});
    trackpad(inside, {0.0F, -20.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "covers").x, left - 42.0F, 0.5F);
    EXPECT_NEAR(getBounds(*gui, "strip").y, top - 40.0F, 0.5F);

    // A wheel that steps up and down right after it turns at once too.
    const float scrolledLeft = getBounds(*gui, "covers").x;
    trackpad(inside, {-30.0F, 0.0F});
    wheel(inside, -1.0F);
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "covers").x, scrolledLeft - 30.0F, 0.5F);
    EXPECT_NEAR(getBounds(*gui, "strip").y, top - 104.0F, 0.5F);
}

TEST_F(ScrollArbiterTest, AGestureStaysWithTheAreaItStartedInWhileTheContentMovesUnderThePointer) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "pageContent", "gap": 0, "children": [
        {"kind": "spacer", "height": 300},
        {"kind": "scroll", "id": "inner", "width": 500, "height": 200, "children": [{"kind": "column", "id": "innerContent", "children": [)" + labels(40) + R"(]}]},
        {"kind": "spacer", "height": 1500}
    ]}]})");
    // clang-format on
    const math::Vec2 point = getBounds(*gui, "page").getMin() + math::Vec2{250.0F, 250.0F};
    const float page = getBounds(*gui, "pageContent").y;
    const float inner = getBounds(*gui, "innerContent").y - getBounds(*gui, "inner").y;

    // The gesture starts over the page, and the inner area that its scroll brings under the pointer never takes it.
    for (int step = 0; step < 5; ++step) {
        trackpad(point, {0.0F, -40.0F});
    }

    frames(kRest);
    EXPECT_TRUE(getBounds(*gui, "inner").contains(point));
    EXPECT_NEAR(getBounds(*gui, "pageContent").y, page - 200.0F, 0.5F);
    EXPECT_EQ(getBounds(*gui, "innerContent").y - getBounds(*gui, "inner").y, inner);

    // The next gesture starts over the inner area, which takes it.
    trackpad(point, {0.0F, -40.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "pageContent").y, page - 200.0F, 0.5F);
    EXPECT_NEAR(getBounds(*gui, "innerContent").y - getBounds(*gui, "inner").y, inner - 40.0F, 0.5F);
}

TEST_F(ScrollArbiterTest, AnAreaAtItsEndLeavesANewGestureToTheAreaAroundIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "pageContent", "gap": 0, "children": [
        {"kind": "scroll", "id": "inner", "width": 500, "height": 300, "children": [{"kind": "column", "id": "innerContent", "children": [)" + labels(40) + R"(]}]},
        {"kind": "spacer", "height": 1500}
    ]}]})");
    // clang-format on
    const float page = getBounds(*gui, "pageContent").y;
    trackpad(getBounds(*gui, "page").getMin() + math::Vec2{250.0F, 350.0F}, {0.0F, -50.0F});
    frames(kRest);
    ASSERT_NEAR(getBounds(*gui, "pageContent").y, page - 50.0F, 0.5F);

    // The inner area shows its start, so a gesture up over it scrolls the page back instead.
    const float inner = getBounds(*gui, "innerContent").y - getBounds(*gui, "inner").y;
    trackpad(getBounds(*gui, "inner").getCenter(), {0.0F, 20.0F});
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "pageContent").y, page - 30.0F, 0.5F);
    EXPECT_EQ(getBounds(*gui, "innerContent").y - getBounds(*gui, "inner").y, inner);
}

TEST_F(ScrollArbiterTest, ShiftTurnsAWheelSideways) {
    auto gui = mountPage();
    const float top = getBounds(*gui, "strip").y;
    const float left = getBounds(*gui, "covers").x;
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "strip").getCenter());
    platform::Event event;
    event.type = platform::Event::Type::MouseScroll;
    event.scroll = {0.0F, -1.0F};
    event.modifiers.shift = true;
    getFixture().handleEvent(event);
    frames(kRest);
    EXPECT_NEAR(getBounds(*gui, "covers").x, left - 64.0F, 0.5F);
    EXPECT_EQ(getBounds(*gui, "strip").y, top);
}

// Content that fingers on a trackpad pulled past an end springs back the moment they leave, while the momentum the system adds after them still arrives and moves nothing.
TEST_F(ScrollArbiterTest, SpringsBackTheMomentFingersLeaveATrackpadWhileItsMomentumGoesOn) {
    using Phase = platform::Event::ScrollPhase;
    auto gui = mountLongPage();
    const math::Vec2 inside = getBounds(*gui, "page").getCenter();
    const float top = getBounds(*gui, "content").y;
    phase(inside, 0.0F, Phase::Began);

    for (int step = 0; step < 6; ++step) {
        phase(inside, 40.0F, Phase::Changed);
    }

    const float stretched = getBounds(*gui, "content").y - top;
    EXPECT_GT(stretched, 40.0F);
    EXPECT_LT(stretched, 240.0F);

    // The content goes on a little with the speed it had and then springs back, never pulled further by the momentum.
    phase(inside, 0.0F, Phase::Ended);
    float peak = stretched;
    for (int step = 0; step < 30; ++step) {
        phase(inside, 20.0F, Phase::Momentum);
        const float now = getBounds(*gui, "content").y - top;
        peak = std::max(peak, now);

        if (step == 0) {
            EXPECT_GT(now, stretched * 0.5F);
        }
    }

    EXPECT_LT(peak, stretched + 20.0F);
    EXPECT_NEAR(getBounds(*gui, "content").y, top, 0.5F);
}

// Fingers that leave a trackpad in the middle of the content fling it with the speed they had, the momentum of the system changes nothing, and fingers that touch the trackpad again stop it.
TEST_F(ScrollArbiterTest, FlingsWithItsOwnMotionWhenFingersLeaveATrackpad) {
    using Phase = platform::Event::ScrollPhase;
    auto gui = mountLongPage();
    const math::Vec2 inside = getBounds(*gui, "page").getCenter();
    trackpad(inside, {0.0F, -1000.0F});
    frames(kRest);
    phase(inside, 0.0F, Phase::Began);

    for (int step = 0; step < 6; ++step) {
        phase(inside, -40.0F, Phase::Changed);
    }

    phase(inside, 0.0F, Phase::Ended);
    const float released = getBounds(*gui, "content").y;

    for (int step = 0; step < 10; ++step) {
        phase(inside, 300.0F, Phase::Momentum);
    }

    const float flung = getBounds(*gui, "content").y;
    EXPECT_LT(flung, released - 100.0F);

    phase(inside, 0.0F, Phase::Began);
    const float caught = getBounds(*gui, "content").y;
    frames(10);
    EXPECT_NEAR(getBounds(*gui, "content").y, caught, 1.0F);
    phase(inside, 0.0F, Phase::Ended);
}

// A precise device without phases never pulls the content past an end, since nothing would tell it to spring back.
TEST_F(ScrollArbiterTest, NeverStretchesTheContentWithAPreciseDeviceWithoutPhases) {
    auto gui = mountLongPage();
    const math::Vec2 inside = getBounds(*gui, "page").getCenter();
    const float top = getBounds(*gui, "content").y;
    for (int step = 0; step < 6; ++step) {
        trackpad(inside, {0.0F, 40.0F});
        EXPECT_EQ(getBounds(*gui, "content").y, top);
    }
}

TEST_F(ScrollArbiterTest, ScrollsTheAreaUnderAnItemDraggedNearItsEdge) {
    auto gui = mountDraggableList();
    const math::Rect2D page = getBounds(*gui, "page");
    const float top = getBounds(*gui, "rows").y;
    const math::Vec2 grab = {page.getCenter().x, page.y + 20.0F};
    pointer(platform::Event::Type::MouseMove, grab);
    frames();
    pointer(platform::Event::Type::MouseDown, grab);
    frames();
    pointer(platform::Event::Type::MouseMove, grab + math::Vec2{0.0F, 20.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("dragStart").value, (core::Json{{"item", "r1"}}));

    // The item at the bottom edge scrolls the page down, and the page stops once the item leaves the edge.
    pointer(platform::Event::Type::MouseMove, {grab.x, page.getBottom() - 4.0F});
    frames(30);
    const float scrolled = getBounds(*gui, "rows").y;
    EXPECT_LT(scrolled, top - 300.0F);
    pointer(platform::Event::Type::MouseMove, page.getCenter());
    frames(2);
    const float resting = getBounds(*gui, "rows").y;
    frames(10);
    EXPECT_EQ(getBounds(*gui, "rows").y, resting);

    // The item drops on a row that the page did not show when the drag started.
    pointer(platform::Event::Type::MouseUp, page.getCenter());
    frames(2);
    const std::string target = findLastEvent("drop").value.at("item").get<std::string>();
    EXPECT_GT(std::stoi(target.substr(1)), 10);
}

// A finger that swipes over a row of a draggable list scrolls the page and leaves the row where it is.
TEST_F(ScrollArbiterTest, ScrollsAPageWhenAFingerSwipesOverADraggableRow) {
    auto gui = mountDraggableList();
    const math::Vec2 inside = getBounds(*gui, "page").getCenter();
    const float top = getBounds(*gui, "rows").y;
    swipe(inside + math::Vec2{0.0F, 100.0F}, inside - math::Vec2{0.0F, 100.0F});
    EXPECT_LT(getBounds(*gui, "rows").y, top - 150.0F);
    EXPECT_EQ(countEvents("rows:dragStart"), 0U);
}

// The mouse that a finger drives for the app never takes the drag from the UI, so the finger still scrolls the page.
TEST_F(ScrollArbiterTest, AFingerScrollsWhileItAlsoDrivesTheMouse) {
    getEngine().getService<input::PointerEmulation>().setTouchAsMouse(true);
    auto gui = mountLongPage();
    const math::Vec2 inside = getBounds(*gui, "page").getCenter();
    const float top = getBounds(*gui, "content").y;
    swipe(inside + math::Vec2{0.0F, 100.0F}, inside - math::Vec2{0.0F, 100.0F});
    EXPECT_LT(getBounds(*gui, "content").y, top - 150.0F);
}

// A finger that holds a row for a long press picks it up, and the page then leaves the finger to the item.
TEST_F(ScrollArbiterTest, PicksUpADraggableRowAfterALongPress) {
    auto gui = mountDraggableList();
    const math::Rect2D page = getBounds(*gui, "page");
    const float top = getBounds(*gui, "rows").y;
    const math::Vec2 grab = {page.getCenter().x, page.y + 20.0F};
    touch(platform::Event::Type::TouchBegan, 1, grab);
    frames(static_cast<int>(getUi().getTheme().getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);

    for (int step = 1; step <= 6; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, grab + math::Vec2{0.0F, 20.0F * static_cast<float>(step)});
        frames();
    }

    EXPECT_EQ(findLastEvent("dragStart").value, (core::Json{{"item", "r1"}}));
    EXPECT_EQ(getBounds(*gui, "rows").y, top);
    touch(platform::Event::Type::TouchEnded, 1, grab + math::Vec2{0.0F, 120.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("drop").value.at("sourceItem"), "r1");
}

// The item that a reorderable collection lifted scrolls the page around the collection once it nears the edge of the page, since the collection shows all its items.
TEST_F(ScrollArbiterTest, ScrollsThePageAroundACollectionUnderItsLiftedItem) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 360, "children": [{"kind": "column", "id": "content", "gap": 0, "children": [
        {"kind": "collection", "id": "queue", "reorderable": true, "height": 300, "gap": 0, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 50}}}},
        {"kind": "spacer", "height": 1500}
    ]}]})");
    // clang-format on
    Collection& queue = gui->getCollection("queue");
    std::vector<CollectionItems::Item> items;
    for (int index = 1; index <= 6; ++index) {
        items.push_back({.id = "i" + std::to_string(index), .type = "row", .fields = core::Json{{"title", "Item " + std::to_string(index)}}});
    }

    auto source = std::make_shared<CollectionItems>();
    source->assign(std::move(items));
    queue.setSource(source);
    frames(3);

    const math::Rect2D page = getBounds(*gui, "page");
    const float top = getBounds(*gui, "content").y;
    const math::Vec2 grab = queue.getBounds().getMin() + math::Vec2{100.0F, 25.0F};
    pointer(platform::Event::Type::MouseMove, grab);
    frames();
    pointer(platform::Event::Type::MouseDown, grab);
    frames();
    pointer(platform::Event::Type::MouseMove, grab + math::Vec2{0.0F, 30.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("dragStart").value.at("item"), "i1");
    pointer(platform::Event::Type::MouseMove, {grab.x, page.getBottom() - 4.0F});
    frames(30);
    EXPECT_LT(getBounds(*gui, "content").y, top - 200.0F);
    pointer(platform::Event::Type::MouseUp, {grab.x, page.getBottom() - 4.0F});
    frames(2);
}

TEST_F(ScrollArbiterTest, AFingerGoesToTheAreaWhoseAxisItsDragFollows) {
    auto gui = mountPage();
    const math::Vec2 inside = getBounds(*gui, "strip").getCenter();
    const float top = getBounds(*gui, "strip").y;
    const float left = getBounds(*gui, "covers").x;

    // A finger that drags up over the strip scrolls the page.
    swipe(inside, inside - math::Vec2{6.0F, 200.0F});
    EXPECT_LT(getBounds(*gui, "strip").y, top - 150.0F);
    EXPECT_EQ(getBounds(*gui, "covers").x, left);

    // A finger that drags sideways scrolls the strip, and the page stays still while the finger wavers up and down.
    const math::Vec2 moved = getBounds(*gui, "strip").getCenter();
    const float scrolledTop = getBounds(*gui, "strip").y;
    swipe(moved, moved - math::Vec2{200.0F, 30.0F});
    EXPECT_LT(getBounds(*gui, "covers").x, left - 150.0F);
    EXPECT_EQ(getBounds(*gui, "strip").y, scrolledTop);
}

TEST_F(ScrollArbiterTest, AFingerGoesToTheInnermostAreaAlongTheSameAxis) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "pageContent", "gap": 0, "children": [
        {"kind": "scroll", "id": "inner", "width": 500, "height": 300, "children": [{"kind": "column", "id": "innerContent", "children": [)" + labels(40) + R"(]}]},
        {"kind": "spacer", "height": 1500}
    ]}]})");
    // clang-format on
    const float page = getBounds(*gui, "pageContent").y;
    const float inner = getBounds(*gui, "innerContent").y;
    const math::Vec2 inside = getBounds(*gui, "inner").getCenter();
    swipe(inside + math::Vec2{0.0F, 100.0F}, inside - math::Vec2{0.0F, 100.0F});
    EXPECT_EQ(getBounds(*gui, "pageContent").y, page);
    EXPECT_LT(getBounds(*gui, "innerContent").y, inner - 150.0F);
}

// Quick flicks and two thumbs land the next finger in the frame after the last one lifted, or before any frame came between them, and the area under it follows it as it followed the one before.
TEST_F(ScrollArbiterTest, FollowsAFingerThatLandsAsAnotherLifts) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "pageContent", "gap": 0, "children": [
        {"kind": "scroll", "id": "inner", "width": 500, "height": 200, "children": [{"kind": "column", "id": "innerContent", "children": [{"kind": "spacer", "height": 4000}]}]},
        {"kind": "spacer", "id": "rest", "height": 4000}
    ]}]})");
    // clang-format on
    const math::Vec2 page = getBounds(*gui, "page").getCenter();
    std::uint64_t finger = 0;
    for (const auto& [content, start] : {std::pair<std::string, math::Vec2>{"innerContent", getBounds(*gui, "inner").getCenter()}, {"pageContent", page + math::Vec2{0.0F, 150.0F}}}) {
        for (const int framesBetween : {1, 0, 1, 0}) {
            const float top = getBounds(*gui, content).y;
            dragAndRest(++finger, start, start - math::Vec2{0.0F, 100.0F});
            EXPECT_LT(getBounds(*gui, content).y, top - 80.0F) << "The content \"" << content << "\" does not follow finger " << finger << ".";
            touch(platform::Event::Type::TouchEnded, finger, start - math::Vec2{0.0F, 100.0F});
            frames(framesBetween);
        }

        frames(kRest);
    }
}

// A finger that lands on another area as the last one lifts takes that area, and the area of the last one stays where it left it.
TEST_F(ScrollArbiterTest, LeavesTheAreaOfAFingerThatLiftsAsAnotherLandsElsewhere) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "gap": 0, "width": 800, "height": 400, "children": [
        {"kind": "scroll", "id": "left", "width": 400, "height": 400, "children": [{"kind": "column", "id": "leftContent", "children": [{"kind": "spacer", "height": 4000}]}]},
        {"kind": "scroll", "id": "right", "width": 400, "height": 400, "children": [{"kind": "column", "id": "rightContent", "children": [{"kind": "spacer", "height": 4000}]}]}
    ]})");
    // clang-format on
    const math::Vec2 left = getBounds(*gui, "left").getCenter();
    const math::Vec2 right = getBounds(*gui, "right").getCenter();
    const math::Vec2 way{0.0F, -100.0F};
    dragAndRest(1, left, left + way);
    const float leftTop = getBounds(*gui, "leftContent").y;
    const float rightTop = getBounds(*gui, "rightContent").y;
    touch(platform::Event::Type::TouchEnded, 1, left + way);
    frames();

    dragAndRest(2, right, right + way);
    EXPECT_LT(getBounds(*gui, "rightContent").y, rightTop - 80.0F);
    EXPECT_NEAR(getBounds(*gui, "leftContent").y, leftTop, 0.5F);
    touch(platform::Event::Type::TouchEnded, 2, right + way);
    frames(kRest);
}

// The GUI of an area may close while a finger drags it, and the next finger scrolls what shows then.
TEST_F(ScrollArbiterTest, ScrollsTheNextAreaOnceTheOneThatAFingerDragsIsGone) {
    auto gui = mountLongPage();
    const math::Vec2 start = getBounds(*gui, "page").getCenter();
    const math::Vec2 way{0.0F, -100.0F};
    dragAndRest(1, start, start + way);
    getUi().unmount(*gui);
    gui = mountLongPage();
    touch(platform::Event::Type::TouchMoved, 1, start);
    frames(2);
    touch(platform::Event::Type::TouchEnded, 1, start);
    frames(kRest);

    const float top = getBounds(*gui, "content").y;
    dragAndRest(2, start, start + way);
    EXPECT_LT(getBounds(*gui, "content").y, top - 80.0F);
    touch(platform::Event::Type::TouchEnded, 2, start + way);
    frames(kRest);
}

// A shelf of covers is a horizontal collection inside a vertical page, and a sideways wheel or trackpad over it scrolls the shelf while the page holds still.
TEST_F(ScrollArbiterTest, ASidewaysGestureOverAHorizontalCollectionScrollsTheCollection) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "gap": 0, "children": [
        {"kind": "spacer", "height": 100},
        {"kind": "collection", "id": "shelf", "axis": "horizontal", "height": 150, "gap": 0, "types": {"cover": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "width": 150}}}},
        {"kind": "spacer", "height": 1500}
    ]}]})");
    // clang-format on
    Collection& shelf = gui->getCollection("shelf");
    std::vector<CollectionItems::Item> items;
    for (int index = 1; index <= 40; ++index) {
        items.push_back({.id = "c" + std::to_string(index), .type = "cover", .fields = core::Json{{"title", "Cover " + std::to_string(index)}}});
    }

    auto source = std::make_shared<CollectionItems>();
    source->assign(std::move(items));
    shelf.setSource(source);
    frames(3);
    const float top = getBounds(*gui, "content").y;

    wheel(shelf.getBounds().getCenter(), 0.0F, -1.0F);
    frames(kRest);
    EXPECT_NEAR(shelf.getScrollOffset(), 64.0, 0.5);
    EXPECT_EQ(getBounds(*gui, "content").y, top);

    trackpad(shelf.getBounds().getCenter(), {-40.0F, 0.0F});
    frames(kRest);
    EXPECT_NEAR(shelf.getScrollOffset(), 104.0, 0.5);
    EXPECT_EQ(getBounds(*gui, "content").y, top);

    // A trackpad that reports the phases of its gestures, as on macOS, drags the shelf sideways the way a finger does.
    using Phase = platform::Event::ScrollPhase;
    const math::Vec2 inside = shelf.getBounds().getCenter();
    sideways(inside, 0.0F, Phase::Began);

    for (int step = 0; step < 5; ++step) {
        sideways(inside, -20.0F, Phase::Changed);
    }

    sideways(inside, 0.0F, Phase::Ended);
    frames(kRest);
    EXPECT_GT(shelf.getScrollOffset(), 190.0);
    EXPECT_EQ(getBounds(*gui, "content").y, top);

    // Fingers that touch the trackpad while the momentum of a scroll of the page still arrives begin a new gesture, so a sideways swipe right after it scrolls the shelf.
    const double before = shelf.getScrollOffset();
    phase(inside, -30.0F, Phase::Began);
    phase(inside, -30.0F, Phase::Changed);
    phase(inside, 0.0F, Phase::Ended);
    phase(inside, -20.0F, Phase::Momentum);
    const float scrolledTop = getBounds(*gui, "content").y;
    EXPECT_LT(scrolledTop, top);
    platform::Event momentum;
    momentum.type = platform::Event::Type::MouseScroll;
    momentum.scroll = {0.0F, -20.0F};
    momentum.preciseScroll = true;
    momentum.scrollPhase = Phase::Momentum;
    getFixture().handleEvent(momentum);
    sideways(getBounds(*gui, "shelf").getCenter(), 0.0F, Phase::Began);

    for (int step = 0; step < 5; ++step) {
        sideways(getBounds(*gui, "shelf").getCenter(), -20.0F, Phase::Changed);
    }

    sideways(getBounds(*gui, "shelf").getCenter(), 0.0F, Phase::Ended);
    frames(kRest);
    EXPECT_GT(shelf.getScrollOffset(), before + 90.0);
}

} // namespace haylen::ui
