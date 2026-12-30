#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Scaling.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A press, its way and its release that arrive between two frames, as every quick touch does in an app of slow frames, do what they do in frames of their own.
class SlowFrameTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Type = platform::Event::Type;

    static constexpr int kSteps = 4;
    static constexpr std::uint64_t kStep = 12'000'000;

    // Sends a finger or the mouse from one point to another, whose release the system took `ago` nanoseconds before now, and runs the frames after it.
    void swipe(math::Vec2 from, math::Vec2 to, bool finger = true, std::uint64_t ago = 0) {
        send(from, to, finger, ago);
        frames(6);
    }

    // Sends the points of a swipe 12 milliseconds apart, with no frame between them, which rests for `rest` nanoseconds before it lifts.
    void send(math::Vec2 from, math::Vec2 to, bool finger, std::uint64_t ago, std::uint64_t rest = 0) {
        const std::uint64_t lifted = getEngine().getInputTime() - ago;
        if (!finger) {
            pointer(Type::MouseMove, from);
            frames(2);
        }

        for (int step = 0; step <= kSteps + 1; ++step) {
            const float share = static_cast<float>(step > kSteps ? kSteps : step) / static_cast<float>(kSteps);
            const bool first = step == 0;
            const bool last = step > kSteps;
            platform::Event event;
            event.time = lifted - static_cast<std::uint64_t>(kSteps + 1 - step) * kStep - (last ? 0 : rest);
            const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
            const math::Vec2 place = viewport.toFramebuffer(from + (to - from) * share + viewport.getVisibleRect().getMin());
            if (finger) {
                event.type = first ? Type::TouchBegan : (last ? Type::TouchEnded : Type::TouchMoved);
                event.touchCount = 1;
                event.touches[0] = {.id = 1, .position = place, .changed = true};
            } else {
                event.type = first ? Type::MouseDown : (last ? Type::MouseUp : Type::MouseMove);
                event.position = place;
                event.mouseButton = input::MouseButton::Left;
            }

            getFixture().handleEvent(event);
        }
    }

    // A page that scrolls a button far taller than it, under a field.
    [[nodiscard]] std::shared_ptr<Gui> mountWall(const std::string& physics) {
        return mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 300}, {"kind": "scroll", "id": "page", "width": 600, "height": 500, "scrollPhysics": ")" + physics + R"(", "children": [{"kind": "column", "gap": 0, "padding": 0, "children": [{"kind": "spacer", "id": "tall", "width": 600, "height": 100}, {"kind": "button", "id": "wall", "text": "Wall", "width": 600, "height": 60000}]}]}]})");
    }

    // Reports that a second finger landed or lifted at a point, which the system took `ago` nanoseconds before now.
    void touchAgo(Type type, math::Vec2 point, std::uint64_t ago) {
        const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
        platform::Event event;
        event.type = type;
        event.time = getEngine().getInputTime() - ago;
        event.touchCount = 1;
        event.touches[0] = {.id = 2, .position = viewport.toFramebuffer(point + viewport.getVisibleRect().getMin()), .changed = true};
        getFixture().handleEvent(event);
    }
};

TEST_F(SlowFrameTest, ClicksAButtonOnce) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "play", "text": "Play"}, {"kind": "toggle", "id": "music"}]})");
    for (const bool finger : {true, false}) {
        SCOPED_TRACE(finger ? "finger" : "mouse");
        clearEvents();
        swipe(getBounds(*gui, "play").getCenter(), getBounds(*gui, "play").getCenter(), finger);
        EXPECT_EQ(countEvents("play:click"), 1U);
        swipe(getBounds(*gui, "music").getCenter(), getBounds(*gui, "music").getCenter(), finger);
        EXPECT_EQ(countEvents("music:change"), 1U);
    }
}

TEST_F(SlowFrameTest, DragsSlidersToWhereThePointerLetGo) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "slider", "id": "volume", "width": 400, "min": 0, "max": 100}, {"kind": "rangeSlider", "id": "price", "width": 400, "min": 0, "max": 100}]})");
    for (const bool finger : {true, false}) {
        SCOPED_TRACE(finger ? "finger" : "mouse");
        gui->set("volume", {{"value", 0}});
        frames(1);
        const math::Rect2D slider = getBounds(*gui, "volume");
        swipe({slider.x + 100.0F, slider.getCenter().y}, {slider.x + 300.0F, slider.getCenter().y}, finger);
        EXPECT_NEAR(gui->getProperties("volume")->at("value").get<double>(), 75.0, 4.0);

        // A tap on the track moves the knob there too.
        swipe({slider.x + 100.0F, slider.getCenter().y}, {slider.x + 100.0F, slider.getCenter().y}, finger);
        EXPECT_NEAR(gui->getProperties("volume")->at("value").get<double>(), 25.0, 4.0);

        clearEvents();
        const math::Rect2D range = getBounds(*gui, "price");
        swipe({range.x + (finger ? 2.0F : 200.0F), range.getCenter().y}, {range.x + (finger ? 200.0F : 100.0F), range.getCenter().y}, finger);
        EXPECT_GE(countEvents("price:change"), 1U);
    }
}

TEST_F(SlowFrameTest, MovesWhatAPressDrags) {
    auto split = mount(R"({"kind": "splitter", "id": "split", "width": 600, "height": 200, "children": [{"kind": "column", "id": "left"}, {"kind": "column", "id": "right"}]})");
    const math::Rect2D before = getBounds(*split, "left");
    const math::Vec2 handle{(before.getRight() + getBounds(*split, "right").x) * 0.5F, before.getCenter().y};
    swipe(handle, handle + math::Vec2{100.0F, 0.0F}, false);
    EXPECT_NEAR(getBounds(*split, "left").width, before.width + 100.0F, 1.0F);
    getUi().unmount(*split);

    auto bag = mount(R"({"kind": "stack", "children": [{"kind": "window", "id": "bag", "title": "Bag", "x": 100, "y": 100, "width": 400, "height": 300}]})");
    frames(30);
    clearEvents();
    const math::Rect2D window = getBounds(*bag, "bag");
    const math::Vec2 title{window.getCenter().x, window.y + 16.0F};
    swipe(title, title + math::Vec2{80.0F, 40.0F}, false);
    EXPECT_NEAR(getBounds(*bag, "bag").x, window.x + 80.0F, 1.0F);
    EXPECT_NEAR(getBounds(*bag, "bag").y, window.y + 40.0F, 1.0F);
    EXPECT_EQ(countEvents("bag:reposition"), 1U);
}

TEST_F(SlowFrameTest, SelectsTextAndDropsWhatTheMouseDragged) {
    auto form = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "textField", "id": "name", "width": 400, "value": "Harbor master"}]})");
    form->listen("name", Component::Notice::SelectionChange, true);
    frames(2);
    const math::Rect2D field = getBounds(*form, "name");
    swipe({field.x + 2.0F, field.getCenter().y}, {field.getRight() - 20.0F, field.getCenter().y}, false);
    EXPECT_EQ(findLastEvent("selectionChange").value.at("to"), 13);
    getUi().unmount(*form);

    auto desk = mount(R"({"kind": "row", "gap": 40, "children": [{"kind": "card", "id": "letter", "width": 120, "height": 80, "draggable": true}, {"kind": "card", "id": "mailbox", "width": 200, "height": 120, "accepts": ["item"]}]})");
    desk->listen("mailbox", Component::Notice::Drop, true);
    clearEvents();
    swipe(getBounds(*desk, "letter").getCenter(), getBounds(*desk, "mailbox").getCenter(), false);
    EXPECT_EQ(findLastEvent("drop").id, "mailbox");
    getUi().unmount(*desk);

    // The first of two slots of a grid drops its item on the second one.
    auto game = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "slotGrid", "id": "bag", "align": "start", "columns": 2, "slots": [{"id": "s1", "count": 3}, {"id": "s2"}]}]})");
    clearEvents();
    const math::Rect2D bag = getBounds(*game, "bag");
    swipe({bag.x + bag.width * 0.25F, bag.getCenter().y}, {bag.x + bag.width * 0.75F, bag.getCenter().y}, false);
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"item", "s2"}, {"source", "bag"}, {"sourceItem", "s1"}}));
}

TEST_F(SlowFrameTest, MovesTheItemOfAListThatTheMouseDragged) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "collection", "id": "list", "width": 400, "height": 600, "gap": 0, "reorderable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}}]})");
    auto items = std::make_shared<CollectionItems>();
    items->assign({{.id = "a", .fields = {{"title", "A"}}}, {.id = "b", .fields = {{"title", "B"}}}, {.id = "c", .fields = {{"title", "C"}}}, {.id = "d", .fields = {{"title", "D"}}}});
    gui->getCollection("list").setSource(items);
    frames(3);
    clearEvents();
    const math::Rect2D list = getBounds(*gui, "list");
    swipe({list.getCenter().x, list.y + 30.0F}, {list.getCenter().x, list.y + 150.0F}, false);
    EXPECT_EQ(findLastEvent("reorder").value, (core::Json{{"item", "a"}, {"from", 1}, {"to", 3}}));
}

TEST_F(SlowFrameTest, TurnsAPageAndClosesASheetWithAFlick) {
    auto gui = mount(R"({"kind": "carousel", "id": "pages", "width": 800, "height": 400, "children": [{"kind": "label", "text": "One"}, {"kind": "label", "text": "Two"}]})");
    const math::Rect2D pages = getBounds(*gui, "pages");
    swipe(pages.getCenter() + math::Vec2{100.0F, 100.0F}, pages.getCenter() + math::Vec2{0.0F, 100.0F});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"page", 2}}));

    getUi().unmount(*gui);
    getFixture().device().resize({480.0F, 1000.0F});
    getUi().setScaling({.mode = Scaling::Mode::Physical, .factor = 1.0F});
    frames(3);
    std::vector<std::string> log;
    const std::shared_ptr<Presentation> sheet = getUi().getNavigation().present(std::make_shared<test::RecordingScreen>(getUi(), "queue", log), {.grabber = true});
    frames(40);
    const math::Vec2 grabber{getUi().getBackend().getLiftedDisplayRect().getCenter().x, getUi().getBackend().getLiftedSafeRect().y + Presentation::kSheetTop + Presentation::kGrabberBand * 0.5F};
    const float scale = getUi().getBackend().getScale();
    swipe(grabber * scale, (grabber + math::Vec2{0.0F, 160.0F}) * scale);
    frames(40);
    EXPECT_TRUE(sheet->isDismissed());
}

// An area flings from the moment the finger leaves, however late the next frame comes, along the curve of every system.
TEST_F(SlowFrameTest, FlingsFromTheMomentTheFingerLeft) {
    // clang-format off
    const auto measure = [this](const std::string& physics, std::uint64_t ago) {
        auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 500, "scrollPhysics": ")" + physics + R"(", "children": [{"kind": "spacer", "id": "tall", "width": 100, "height": 60000}]})");
        const float start = getBounds(*gui, "tall").y;
        const math::Vec2 center = getBounds(*gui, "page").getCenter();
        swipe(center + math::Vec2{0.0F, 100.0F}, center - math::Vec2{0.0F, 100.0F}, true, ago);
        const float early = start - getBounds(*gui, "tall").y;
        frames(600);
        const float whole = start - getBounds(*gui, "tall").y;
        getUi().unmount(*gui);
        return early / whole;
    };
    // clang-format on

    constexpr std::uint64_t kLate = 250'000'000;
    for (const std::string physics : {"stretch", "bounce", "clamp"}) {
        EXPECT_GT(measure(physics, kLate), measure(physics, 0) + 0.2F) << physics;
    }
}

// Two presses of an arrow between two frames move the focus twice, two of accept click twice, and a key that a node takes for itself stays with the node.
TEST_F(SlowFrameTest, CountsEveryPressOfAKey) {
    auto gui = mount(R"({"kind": "row", "children": [{"kind": "button", "id": "a", "text": "A"}, {"kind": "button", "id": "b", "text": "B"}, {"kind": "button", "id": "c", "text": "C"}, {"kind": "button", "id": "d", "text": "D", "keys": ["enter"]}]})");
    gui->command(getUi().getContext(), "a", "focus", core::Json::object());
    frames(2);

    // The first arrow shows where the focus is.
    key(input::Key::Right);
    ASSERT_TRUE(isFocused(*gui, "a"));

    // clang-format off
    const auto press = [this](input::Key code, int times) {
        for (int index = 0; index < times * 2; ++index) {
            getFixture().handleEvent({.type = index % 2 == 0 ? Type::KeyDown : Type::KeyUp, .key = code});
        }
    };
    // clang-format on

    press(input::Key::Left, 1);
    press(input::Key::Right, 2);
    frames(4);
    EXPECT_TRUE(isFocused(*gui, "c"));

    clearEvents();
    press(input::Key::Enter, 3);
    frames(5);
    EXPECT_EQ(countEvents("c:click"), 3U);

    press(input::Key::Right, 1);
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "d"));
    press(input::Key::Enter, 2);
    frames(4);
    EXPECT_EQ(countEvents("d:click"), 0U);
}

// An app that stands still for longer than a whole fling hears the finger lift and land again in one frame, and the finger catches the content where it was as it landed, as it does in an app of quick frames, and presses nothing.
TEST_F(SlowFrameTest, CatchesTheFlingOfAFingerThatLiftedAndLandedWhileTheAppStoodStill) {
    // clang-format off
    const auto measure = [this](const std::string& physics, bool edits, bool frozen) {
        auto gui = mountWall(physics);
        if (edits) {
            gui->command(getUi().getContext(), "name", "focus", core::Json::object());
            frames(3);
        }

        clearEvents();
        const float start = getBounds(*gui, "tall").y;
        const math::Vec2 center = getBounds(*gui, "page").getCenter();
        send(center + math::Vec2{0.0F, 100.0F}, center - math::Vec2{0.0F, 100.0F}, true, frozen ? 4'000'000'000 : 0);
        if (!frozen) {
            frames(12);
        }

        touchAgo(Type::TouchBegan, center, frozen ? 3'800'000'000 : 0);
        frames(10);
        const float caught = start - getBounds(*gui, "tall").y;
        touchAgo(Type::TouchEnded, center, 0);
        frames(60);
        EXPECT_NEAR(start - getBounds(*gui, "tall").y, caught, 1.0F);
        EXPECT_EQ(countEvents("wall:click"), 0U);
        getUi().unmount(*gui);
        return caught;
    };
    // clang-format on

    for (const bool edits : {false, true}) {
        for (const std::string physics : {"stretch", "bounce", "clamp"}) {
            SCOPED_TRACE(physics + (edits ? " while a field edits" : ""));
            const float quick = measure(physics, edits, false);
            EXPECT_GT(quick, 250.0F);
            EXPECT_NEAR(measure(physics, edits, true), quick, quick * 0.1F);
        }
    }
}

// A finger that rests before it lifts flings nothing, so the tap after it presses what it touched, also when the app stood still for both.
TEST_F(SlowFrameTest, PressesAfterAFingerThatRestedBeforeItLifted) {
    auto gui = mountWall("stretch");
    clearEvents();
    const math::Vec2 center = getBounds(*gui, "page").getCenter();
    send(center + math::Vec2{0.0F, 100.0F}, center - math::Vec2{0.0F, 100.0F}, true, 1'000'000'000, 400'000'000);
    touchAgo(Type::TouchBegan, center, 800'000'000);
    touchAgo(Type::TouchEnded, center, 750'000'000);
    frames(10);
    EXPECT_EQ(countEvents("wall:click"), 1U);
}

} // namespace haylen::ui
