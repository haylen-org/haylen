#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

// A finger that drags at a constant speed, whose touches the system takes at times of its own between the frames.
class DragFollowTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr double kFrame = 1.0 / 60.0;

    // Half a unit for the rows that stand on whole pixels.
    static constexpr float kTolerance = 0.51F;

    // The seconds between the touches of a screen, one after the other and again from the first.
    struct Screen {
        std::string name;
        std::vector<double> gaps;
    };

    // Where the finger was in the newest touch and how far the content moved, along the way of the finger, in each frame since it landed.
    struct Step {
        float finger = 0.0F;
        float content = 0.0F;
    };

    [[nodiscard]] static std::vector<Screen> getScreens() {
        return {{"60", {1.0 / 60.0}}, {"90", {1.0 / 90.0}}, {"120", {1.0 / 120.0}}, {"240", {1.0 / 240.0}}, {"uneven", {0.004, 0.011, 0.007, 0.013, 0.006, 0.009}}};
    }

    [[nodiscard]] float getSlop() {
        return getUi().getBackend().getScrollArbiter().getDragSlop();
    }

    // Sends a touch of the one finger, which the system took some seconds after the finger landed.
    void send(platform::Event::Type type, math::Vec2 point, double seconds) {
        const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
        platform::Event event;
        event.type = type;
        event.time = landed + static_cast<std::uint64_t>(seconds * 1.0e9);
        event.touchCount = 1;
        event.touches[0] = {.id = 1, .position = viewport.toFramebuffer(point + viewport.getVisibleRect().getMin()), .changed = true};
        getFixture().handleEvent(event);
    }

    // Drags a finger from a point at a speed in units per second, along the way that the speed points to, and reads after each frame how far the content moved. The touches of the time that a frame shows reach the engine before the frame.
    [[nodiscard]] std::vector<Step> drag(math::Vec2 from, math::Vec2 speed, const Screen& screen, int count, core::FunctionRef<float()> readContent) {
        std::vector<Step> steps;
        const float start = readContent();
        landed = getEngine().getInputTime();
        send(platform::Event::Type::TouchBegan, from, 0.0);
        lastTouch = 0.0;
        std::size_t gap = 0;
        for (int frame = 1; frame <= count; ++frame) {
            for (double next = lastTouch + screen.gaps[gap % screen.gaps.size()]; next <= frame * kFrame + 1.0e-6; next += screen.gaps[gap % screen.gaps.size()]) {
                send(platform::Event::Type::TouchMoved, from + speed * static_cast<float>(next), next);
                lastTouch = next;
                ++gap;
            }

            frames();
            steps.push_back({.finger = speed.getLength() * static_cast<float>(lastTouch), .content = std::fabs(readContent() - start)});
        }

        lastPoint = from + speed * static_cast<float>(lastTouch);
        return steps;
    }

    void lift() {
        send(platform::Event::Type::TouchEnded, lastPoint, lastTouch);
        frames(4 * kSettleFrames);
    }

    // The content lies at the newest touch less the slop in every frame, so it neither waits nor jumps.
    void expectFollows(std::span<const Step> steps) {
        const float slop = getSlop();
        for (std::size_t frame = 0; frame < steps.size(); ++frame) {
            EXPECT_NEAR(steps[frame].content, std::max(0.0F, steps[frame].finger - slop), kTolerance) << "in frame " << frame + 1;
        }
    }

    [[nodiscard]] std::shared_ptr<Gui> mountList(const std::string& cell) {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "collection", "id": "list", "width": 600, "height": 900, "gap": 0, "types": {"row": {"template": )" + cell + R"(, "estimatedSize": 60}}}]})");
        std::vector<CollectionItems::Item> items(1000);
        for (std::size_t index = 0; index < items.size(); ++index) {
            items[index] = {.id = "i" + std::to_string(index), .fields = {{"title", "Row"}}};
        }

        auto source = std::make_shared<CollectionItems>();
        source->assign(std::move(items));
        gui->getCollection("list").setSource(source);
        frames(3);
        return gui;
    }

    [[nodiscard]] std::shared_ptr<Gui> mountPage(const std::string& child) {
        return mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "width": 600, "height": 600, "children": [{"kind": "column", "id": "content", "gap": 0, "children": [{"kind": "spacer", "height": 200}, )" + child + R"(, {"kind": "spacer", "height": 9000}]}]}]})");
    }

    double lastTouch = 0.0;
    math::Vec2 lastPoint;

  private:
    std::uint64_t landed = 0;
};

// The rows lie under the finger in every frame, from the first one that shows it past the slop, whatever they hold, how fast it goes and how often its screen reads it.
TEST_F(DragFollowTest, AListFollowsTheFingerFromTheFrameThatPassesTheSlop) {
    for (const std::string& cell : {R"({"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60})", R"({"kind": "button", "part": "title", "bind": {"text": "title"}, "height": 60})"}) {
        for (const Screen& screen : getScreens()) {
            for (const float speed : {300.0F, 1200.0F, 3000.0F}) {
                SCOPED_TRACE(cell + " at " + std::to_string(speed) + " on a screen of " + screen.name);
                auto gui = mountList(cell);
                const Collection& list = gui->getCollection("list");
                const math::Vec2 from = getBounds(*gui, "list").getCenter() + math::Vec2{0.0F, 350.0F};
                expectFollows(drag(from, {0.0F, -speed}, screen, 12, [&list] { return static_cast<float>(list.getScrollOffset()); }));
                lift();
                EXPECT_EQ(countEvents("list:select"), 0U);
                getUi().unmount(*gui);
                frames(2);
            }
        }
    }
}

// The slop comes off once, so a finger that turns back over the place where it landed moves the rows in every frame, on that side too.
TEST_F(DragFollowTest, AListFollowsAFingerThatTurnsBackOverItsStart) {
    auto gui = mountList(R"({"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60})");
    Collection& list = gui->getCollection("list");
    list.scrollTo(50, {});
    frames(kSettleFrames);
    const math::Vec2 from = getBounds(*gui, "list").getCenter();
    const double before = list.getScrollOffset();
    touch(platform::Event::Type::TouchBegan, 1, from);
    frames();
    for (int step = 1; step <= 40; ++step) {
        const float way = step <= 10 ? 6.0F * static_cast<float>(step) : (step <= 30 ? 60.0F - 6.0F * static_cast<float>(step - 10) : -60.0F + 6.0F * static_cast<float>(step - 30));
        touch(platform::Event::Type::TouchMoved, 1, from - math::Vec2{0.0F, way});
        frames();
        const float shown = way >= getSlop() || step > 10 ? way - getSlop() : 0.0F;
        EXPECT_NEAR(list.getScrollOffset() - before, shown, kTolerance) << "in step " << step;
    }

    touch(platform::Event::Type::TouchEnded, 1, from);
    frames(kSettleFrames);
}

// A platform that hands the touches as they come, at times of their own, tells when a frame shows, and the rows then take equal steps under a steady finger, however many touches each frame got.
TEST_F(DragFollowTest, AListTakesEvenStepsUnderTouchesAtTimesOfTheirOwn) {
    for (const Screen& screen : {Screen{"90", {1.0 / 90.0}}, Screen{"120", {1.0 / 120.0}}, Screen{"120 in whole milliseconds", {0.008, 0.009, 0.008}}}) {
        SCOPED_TRACE("On a screen of " + screen.name);
        auto gui = mountList(R"({"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60})");
        const Collection& list = gui->getCollection("list");
        const math::Vec2 from = getBounds(*gui, "list").getCenter() + math::Vec2{0.0F, 350.0F};
        getFixture().setTellingRefresh(true);
        const std::vector<Step> steps = drag(from, {0.0F, -1200.0F}, screen, 24, [&list] { return static_cast<float>(list.getScrollOffset()); });
        getFixture().setTellingRefresh(false);
        for (std::size_t frame = 3; frame < steps.size(); ++frame) {
            EXPECT_NEAR(steps[frame].content - steps[frame - 1].content, 1200.0F / 60.0F, 1.6F) << "in frame " << frame + 1;
        }

        lift();
        getUi().unmount(*gui);
        frames(2);
    }
}

// Everything else that a finger holds takes the same equal steps, since the engine places the finger before anything reads it, and so does a game that reads the finger itself.
TEST_F(DragFollowTest, EverythingUnderAFingerTakesEvenStepsUnderTouchesAtTimesOfTheirOwn) {
    const Screen screen{"120 in whole milliseconds", {0.008, 0.009, 0.008}};
    // clang-format off
    const auto expectEven = [](const std::vector<Step>& steps, float step) {
        for (std::size_t frame = 4; frame < steps.size(); ++frame) {
            EXPECT_NEAR(steps[frame].content - steps[frame - 1].content, step, step * 0.09F) << "in frame " << frame + 1;
        }
    };
    // clang-format on

    getFixture().setTellingRefresh(true);
    auto gui = mountPage(R"({"kind": "slider", "id": "target", "min": 0, "max": 1000, "value": 100, "width": 580, "height": 60})");
    const math::Rect2D slider = getBounds(*gui, "target");
    const auto readValue = [this] { return countEvents("target:change") == 0 ? 0.0F : getLastEvent().value.at("value").get<float>(); };
    const std::vector<Step> slides = drag({slider.x + slider.width * 0.2F, slider.getCenter().y}, {1200.0F, 0.0F}, screen, 16, readValue);
    expectEven(slides, (slides.back().content - slides[3].content) / static_cast<float>(slides.size() - 4));
    EXPECT_GT(slides.back().content - slides[3].content, 300.0F);
    lift();
    getUi().unmount(*gui);

    const input::Input& input = getEngine().getService<input::Input>();
    const auto readFinger = [&input] { return input.getTouches().empty() ? 0.0F : input.getTouches().front().position.x - input.getTouches().front().startPosition.x; };
    expectEven(drag({300.0F, 300.0F}, {1200.0F, 0.0F}, screen, 16, readFinger), 20.0F);

    // The finger lifts where the screen felt it, after the last place that a frame showed.
    const float shown = readFinger();
    send(platform::Event::Type::TouchEnded, lastPoint, lastTouch);
    getFixture().setTellingRefresh(false);
    EXPECT_NEAR(readFinger(), 1200.0F * static_cast<float>(lastTouch), 0.5F);
    EXPECT_LT(std::fabs(readFinger() - shown), 1200.0F * 0.013F);
    frames(kSettleFrames);
}

// The places that the engine works out are no samples of the finger, so a flick throws a list as far as without them.
TEST_F(DragFollowTest, AFlickThrowsTheListAsFarWhateverTheEnginePlaces) {
    std::vector<double> ends;
    for (const bool tells : {false, true}) {
        auto gui = mountList(R"({"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60})");
        const Collection& list = gui->getCollection("list");
        getFixture().setTellingRefresh(tells);
        static_cast<void>(drag(getBounds(*gui, "list").getCenter() + math::Vec2{0.0F, 350.0F}, {0.0F, -1500.0F}, {"120 in whole milliseconds", {0.008, 0.009, 0.008}}, 12, [&list] { return static_cast<float>(list.getScrollOffset()); }));
        send(platform::Event::Type::TouchEnded, lastPoint, lastTouch);
        frames(240);
        getFixture().setTellingRefresh(false);
        ends.push_back(list.getScrollOffset());
        getUi().unmount(*gui);
        frames(2);
    }

    EXPECT_GT(ends.front(), 600.0);
    EXPECT_NEAR(ends.back(), ends.front(), 2.0);
}

// A finger that starts on a button lets it go without a click, and one that starts in a field scrolls the page around it, each from the frame that passes the slop.
TEST_F(DragFollowTest, APageFollowsAFingerThatStartsOnAControl) {
    for (const std::string& child : {R"({"kind": "button", "id": "target", "text": "Go", "width": 500, "height": 200})", R"({"kind": "textField", "id": "target", "width": 500, "height": 200})", R"({"kind": "label", "id": "target", "text": "Text", "width": 500, "height": 200})"}) {
        SCOPED_TRACE(child);
        auto gui = mountPage(child);
        const math::Vec2 from = getBounds(*gui, "target").getCenter();
        expectFollows(drag(from, {0.0F, -1200.0F}, {"90", {1.0 / 90.0}}, 12, [this, &gui] { return getBounds(*gui, "content").y; }));
        lift();
        EXPECT_EQ(countEvents("target:click"), 0U);
        EXPECT_FALSE(getUi().getBackend().isEditingText());
        getUi().unmount(*gui);
        frames(2);
    }
}

// The pages of a carousel follow a finger from the end of the slop on, on the page itself, on a control in it and on the arrow over it, and stay under one that scrolls the page around the carousel.
TEST_F(DragFollowTest, ACarouselFollowsAFingerFromTheEndOfTheSlop) {
    const Screen screen{"120", {1.0 / 120.0}};
    for (const std::string& start : {"p1", "press", "arrow"}) {
        SCOPED_TRACE("The finger starts on " + start);
        auto gui = mountPage(R"({"kind": "carousel", "id": "target", "page": 2, "indicators": false, "width": 500, "height": 200, "children": [{"kind": "label", "text": "First"}, {"kind": "column", "id": "p1", "alignItems": "center", "children": [{"kind": "label", "text": "Second"}, {"kind": "button", "id": "press", "text": "Go"}]}, {"kind": "label", "text": "Third"}]})");
        frames(2 * kSettleFrames);
        const math::Rect2D pages = getBounds(*gui, "target");
        const float inset = getMetric(Theme::Metric::ItemSpacing) + getMetric(Theme::Metric::ControlHeight) * 0.4F;
        const math::Vec2 from = start == "arrow" ? math::Vec2{pages.getRight() - inset, pages.getCenter().y} : getBounds(*gui, start).getCenter();
        const auto readPages = [this, &gui] { return getBounds(*gui, "press").x; };
        const float before = readPages();
        for (const Step& step : drag(from, {0.0F, -600.0F}, screen, 8, readPages)) {
            EXPECT_EQ(step.content, 0.0F);
        }

        lift();
        getUi().unmount(*gui);
        frames(2);

        gui = mountPage(R"({"kind": "carousel", "id": "target", "page": 2, "indicators": false, "width": 500, "height": 200, "children": [{"kind": "label", "text": "First"}, {"kind": "column", "id": "p1", "alignItems": "center", "children": [{"kind": "label", "text": "Second"}, {"kind": "button", "id": "press", "text": "Go"}]}, {"kind": "label", "text": "Third"}]})");
        frames(2 * kSettleFrames);
        EXPECT_EQ(readPages(), before);
        expectFollows(drag(from, {-600.0F, 0.0F}, screen, 8, readPages));
        lift();
        EXPECT_EQ(countEvents("press:click"), 0U);
        getUi().unmount(*gui);
        frames(2);
    }
}

// A slider takes the finger that lands on it, so the page around it never moves, however fast the finger leaves the slider.
TEST_F(DragFollowTest, ASliderKeepsTheFingerFromThePageAroundIt) {
    auto gui = mountPage(R"({"kind": "slider", "id": "target", "min": 0, "max": 1, "value": 0.5, "width": 500, "height": 200})");
    const math::Vec2 from = getBounds(*gui, "target").getCenter();
    for (const Step& step : drag(from, {900.0F, -1200.0F}, {"120", {1.0 / 120.0}}, 10, [this, &gui] { return getBounds(*gui, "content").y; })) {
        EXPECT_EQ(step.content, 0.0F);
    }

    lift();
}

// A finger that held a row for a long press and moves on before the next frame carries the row, and the page stays.
TEST_F(DragFollowTest, AnItemThatALongPressPickedUpKeepsTheFinger) {
    auto gui = mountPage(R"({"kind": "list", "id": "target", "draggable": true, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}]})");
    const math::Rect2D row = getBounds(*gui, "target");
    const math::Vec2 from{row.getCenter().x, row.y + 20.0F};
    const float top = getBounds(*gui, "content").y;
    touch(platform::Event::Type::TouchBegan, 1, from);
    frames(static_cast<int>(getUi().getContext().getLongPressDuration() * 60.0F) + 2);
    for (int step = 1; step <= 6; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, from - math::Vec2{0.0F, 30.0F * static_cast<float>(step)});
        frames();
        EXPECT_EQ(getBounds(*gui, "content").y, top) << "in step " << step;
    }

    EXPECT_EQ(countEvents("target:dragStart"), 1U);
    touch(platform::Event::Type::TouchEnded, 1, from - math::Vec2{0.0F, 180.0F});
    frames(2);
}

// A list that scrolls sideways inside a page takes the finger that moves along it, and the page the finger that moves up, each from its first frame past the slop.
TEST_F(DragFollowTest, TheAxisOfTheFingerPicksTheAreaAtOnce) {
    auto gui = mountPage(R"({"kind": "scroll", "id": "target", "axis": "horizontal", "width": 500, "height": 200, "children": [{"kind": "row", "id": "covers", "children": [{"kind": "spacer", "width": 9000, "height": 100}]}]})");
    const math::Vec2 from = getBounds(*gui, "target").getCenter();
    const auto readPage = [this, &gui] { return getBounds(*gui, "content").y; };
    const auto readCovers = [this, &gui] { return getBounds(*gui, "covers").x; };
    const Screen screen{"120", {1.0 / 120.0}};
    const float top = readPage();
    const float left = readCovers();
    expectFollows(drag(from, {-1200.0F, 0.0F}, screen, 10, readCovers));
    EXPECT_EQ(readPage(), top);
    lift();
    const float scrolled = readCovers();
    EXPECT_LT(scrolled, left);
    expectFollows(drag(from, {0.0F, -1200.0F}, screen, 10, readPage));
    EXPECT_EQ(readCovers(), scrolled);
    lift();
}

} // namespace haylen::ui
