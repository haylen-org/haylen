#include <gtest/gtest.h>

#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class NodeGestureTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Type = platform::Event::Type;
    using Notice = Component::Notice;

    std::shared_ptr<Gui> mountListening(const std::string& json, std::string_view id, const std::vector<Notice>& notices) {
        std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(json), Placement::Screen);
        for (const Notice notice : notices) {
            gui->listen(id, notice, true);
        }

        getUi().mount(gui, 0);
        frames(2);
        clearEvents();
        return gui;
    }

    void move(std::uint64_t id, math::Vec2 point) {
        touch(Type::TouchMoved, id, point);
        frames();
    }

    // Moves a finger and runs the frame that delivers what it caused.
    void moveAndHear(std::uint64_t id, math::Vec2 point) {
        move(id, point);
        frames();
    }
};

// Two fingers on a card, one of them on a button inside it, pinch the card: the button never clicks, and the card hears how far they part and turn, and that the pinch ended.
TEST_F(NodeGestureTest, PinchesACardWithTwoFingers) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "map", "width": 400, "height": 300, "children": [{"kind": "button", "id": "pin", "text": "Pin"}]}]})", "map", {Notice::PinchStart, Notice::Pinch, Notice::PinchEnd});
    const math::Vec2 first = getBounds(*gui, "pin").getCenter();
    const math::Vec2 second = first + math::Vec2{100.0F, 0.0F};
    touch(Type::TouchBegan, 1, first);
    frames(2);
    touch(Type::TouchBegan, 2, second);
    frames(2);
    EXPECT_EQ(countEvents("map:pinchStart"), 1U);

    moveAndHear(2, first + math::Vec2{200.0F, 0.0F});
    EXPECT_FLOAT_EQ(findLastEvent("pinch").value.at("scale").get<float>(), 2.0F);
    EXPECT_NEAR(findLastEvent("pinch").value.at("deltaX").get<float>(), 50.0F, 0.01F);
    moveAndHear(2, first + math::Vec2{0.0F, 200.0F});
    EXPECT_NEAR(findLastEvent("pinch").value.at("rotation").get<float>(), std::numbers::pi_v<float> * 0.5F, 0.001F);

    // Fingers at rest tell nothing.
    const std::size_t told = countEvents("map:pinch");
    frames(5);
    EXPECT_EQ(countEvents("map:pinch"), told);

    touch(Type::TouchEnded, 1, first);
    frames(2);
    EXPECT_EQ(countEvents("map:pinchEnd"), 1U);
    EXPECT_EQ(findLastEvent("pinchEnd").value.at("cancelled"), false);
    touch(Type::TouchEnded, 2, first + math::Vec2{0.0F, 200.0F});
    frames(2);
    EXPECT_EQ(countEvents("map:pinchEnd"), 1U);
    EXPECT_EQ(countEvents("pin:click"), 0U);
}

// A pinch inside a scroll holds the content, and a node that hides in the middle of it ends it as cancelled.
TEST_F(NodeGestureTest, HoldsTheScrollAroundAPinchAndEndsItWithTheNode) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "height": 300, "children": [{"kind": "column", "children": [{"kind": "card", "id": "map", "width": 400, "height": 280}, )" + labels(40) + "]}]}]}", "map", {Notice::PinchStart, Notice::PinchEnd});
    const float top = getBounds(*gui, "map").y;
    const math::Vec2 center = getBounds(*gui, "map").getCenter();
    touch(Type::TouchBegan, 1, center);
    touch(Type::TouchBegan, 2, center + math::Vec2{80.0F, 0.0F});
    frames(2);
    move(1, center - math::Vec2{0.0F, 80.0F});
    move(2, center + math::Vec2{80.0F, -80.0F});
    EXPECT_EQ(countEvents("map:pinchStart"), 1U);
    EXPECT_FLOAT_EQ(getBounds(*gui, "map").y, top);

    gui->set("map", {{"visible", false}});
    frames(2);
    EXPECT_EQ(findLastEvent("pinchEnd").value.at("cancelled"), true);
}

// A row of a list that scrolls up and down hears the flick to its side, also one that starts on its button, while a flick along the list scrolls it, and a slow or a short way is no swipe.
TEST_F(NodeGestureTest, SwipesARowOfAList) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "height": 300, "width": 600, "children": [{"kind": "column", "children": [{"kind": "card", "id": "row", "children": [{"kind": "button", "id": "open", "text": "Open", "width": 500}]}, )" + labels(40) + "]}]}]}", "row", {Notice::Swipe});
    const math::Vec2 center = getBounds(*gui, "open").getCenter();
    const float top = getBounds(*gui, "row").y;
    // clang-format off
    const auto flick = [this, center](math::Vec2 way, int steps) {
        touch(Type::TouchBegan, 1, center);
        frames();
        for (int step = 1; step <= steps; ++step) {
            move(1, center + way * (static_cast<float>(step) / static_cast<float>(steps)));
        }

        touch(Type::TouchEnded, 1, center + way);
        frames(3);
    };
    // clang-format on

    flick({-160.0F, 30.0F}, 6);
    ASSERT_EQ(countEvents("row:swipe"), 1U);
    EXPECT_EQ(findLastEvent("swipe").value.at("direction"), "left");
    EXPECT_NEAR(findLastEvent("swipe").value.at("deltaX").get<float>(), -160.0F, 0.01F);
    EXPECT_GT(findLastEvent("swipe").value.at("speed").get<float>(), 500.0F);
    EXPECT_EQ(countEvents("open:click"), 0U);
    EXPECT_FLOAT_EQ(getBounds(*gui, "row").y, top);

    clearEvents();
    flick({160.0F, 0.0F}, 60);
    flick({40.0F, 0.0F}, 4);
    flick({0.0F, -160.0F}, 6);
    EXPECT_EQ(countEvents("row:swipe"), 0U);
    EXPECT_LT(getBounds(*gui, "row").y, top);
}

// A release says whether the press ended as something else: the list that scrolled with the finger, the system that took it or the node that hid, and not for a finger that lifts on the node or slides off it.
TEST_F(NodeGestureTest, TellsAReleaseThatIsNoneOfThePerson) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "height": 300, "width": 600, "children": [{"kind": "column", "children": [{"kind": "card", "id": "row", "width": 500, "height": 200}, )" + labels(40) + "]}]}]}", "row", {Notice::Press, Notice::Release});
    const math::Vec2 center = getBounds(*gui, "row").getCenter();
    // clang-format off
    const auto release = [this, center](math::Vec2 way, Type end) {
        clearEvents();
        touch(Type::TouchBegan, 1, center);
        frames(2);
        move(1, center + way);
        touch(end, 1, center + way);
        frames(3);
        return findLastEvent("release").value.at("cancelled");
    };
    // clang-format on

    EXPECT_EQ(release({}, Type::TouchEnded), false);
    EXPECT_EQ(release({400.0F, 0.0F}, Type::TouchEnded), false);
    EXPECT_EQ(release({}, Type::TouchCancelled), true);
    EXPECT_EQ(release({0.0F, -60.0F}, Type::TouchEnded), true);

    // The flick took the row out of the view, so the page goes back to it, and the next press starts anew.
    frames(kSettleFrames);
    gui->command(getUi().getContext(), "page", "scrollTo", {{"offset", 0}, {"animated", false}});
    frames(3);
    EXPECT_EQ(release({}, Type::TouchEnded), false);

    clearEvents();
    touch(Type::TouchBegan, 1, getBounds(*gui, "row").getCenter());
    frames(2);
    gui->set("row", {{"visible", false}});
    frames(2);
    EXPECT_EQ(findLastEvent("release").value.at("cancelled"), true);
}

} // namespace haylen::ui
