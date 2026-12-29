#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Pen.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class NodeEventTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Notice = Component::Notice;

    // Mounts a GUI whose listed nodes report the given events from the moment it mounts.
    std::shared_ptr<Gui> mountListening(const std::string& json, const std::vector<std::pair<std::string, std::vector<Notice>>>& listening) {
        std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(json), Placement::Screen);
        for (const auto& [id, notices] : listening) {
            for (const Notice notice : notices) {
                gui->listen(id, notice, true);
            }
        }

        getUi().mount(gui, 0);
        frames(2);
        return gui;
    }

    [[nodiscard]] math::Vec2 toDesign(math::Vec2 point) {
        return point + getEngine().getService<graphics::Viewport>().getVisibleRect().getMin();
    }

    // The fields that the press, the drag and the release of a pointer that reports no pen add to the event, which stay at rest.
    [[nodiscard]] static core::Json atRest(core::Json value, std::string_view device) {
        value.update({{"device", device}, {"pressure", 0.0F}, {"tiltX", 0.0F}, {"tiltY", 0.0F}, {"rotation", 0.0F}});
        return value;
    }

    // Moves, presses or lifts a pen that reports the reading, as the mouse while it hovers and as a finger while it touches the screen.
    void pen(platform::Event::Type type, math::Vec2 point, const platform::Pen& reading) {
        const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
        const math::Vec2 place = viewport.toFramebuffer(point + viewport.getVisibleRect().getMin());
        platform::Event event;
        event.type = type;
        const bool touching = type == platform::Event::Type::TouchBegan || type == platform::Event::Type::TouchMoved || type == platform::Event::Type::TouchEnded;
        if (touching) {
            event.touchCount = 1;
            event.touches[0] = {.id = 7, .position = place, .changed = true, .fromPen = true, .pen = reading};
        } else {
            event.position = place;
            event.fromPen = true;
            event.pen = reading;
        }

        getEngine().handleEvent(event);
    }

    void scroll(math::Vec2 point, math::Vec2 steps) {
        pointer(platform::Event::Type::MouseMove, point);
        frames();
        platform::Event event;
        event.type = platform::Event::Type::MouseScroll;
        event.scroll = steps;
        getEngine().handleEvent(event);
        frames(2);
    }
};

TEST_F(NodeEventTest, ReportsWhenNodesJoinShowHideAndLeave) {
    const std::vector<Notice> lifecycle{Notice::Mount, Notice::Unmount, Notice::Show, Notice::Hide};
    auto gui = mountListening(R"({"kind": "column", "id": "box", "children": [{"kind": "card", "id": "card"}, {"kind": "label", "id": "plain", "text": "Plain"}]})", {{"card", lifecycle}});
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:mount", "card:show"}));

    clearEvents();
    gui->set("card", {{"visible", false}});
    frames(2);
    gui->set("card", {{"visible", true}});
    frames(2);
    gui->setVisible(false);
    frames(2);
    gui->setVisible(true);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:hide", "card:show", "card:hide", "card:show"}));

    // A node that leaves reports it before the change returns, and the nodes that arrive report joining once the GUI draws.
    clearEvents();
    gui->replaceChildren("box", core::Json::parse(R"([{"kind": "card", "id": "fresh"}])"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:unmount"}));
    gui->listen("fresh", Notice::Mount, true);
    gui->listen("fresh", Notice::Unmount, true);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:unmount", "fresh:mount"}));

    // A node that leaves before its GUI drew never joined, so it reports neither.
    clearEvents();
    gui->replaceChildren("box", core::Json::parse(R"([{"kind": "card", "id": "brief"}])"));
    gui->listen("brief", Notice::Mount, true);
    gui->listen("brief", Notice::Unmount, true);
    gui->replaceChildren("box", core::Json::parse(R"([{"kind": "card", "id": "last"}])"));
    gui->listen("last", Notice::Unmount, true);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"fresh:unmount"}));

    clearEvents();
    EXPECT_TRUE(getUi().unmount(*gui));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"last:unmount"}));

    // A GUI mounted again reports joining again.
    clearEvents();
    gui->listen("last", Notice::Mount, true);
    getUi().mount(gui, 0);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"last:mount"}));
}

// A combo box tells its list open and closed: by a press on it, by a choice in it and because it hides while the list is open.
TEST_F(NodeEventTest, ReportsAPopupThatOpensAndCloses) {
    auto gui = mountListening(R"({"kind": "column", "align": "start", "children": [{"kind": "combo", "id": "mode", "width": 200, "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}], "selected": "easy"}]})", {{"mode", {Notice::Open, Notice::Close}}});
    clearEvents();
    click(*gui, "mode");
    frames(getTransitionFrames());
    EXPECT_EQ(countEvents("mode:open"), 1U);
    EXPECT_EQ(countEvents("mode:close"), 0U);
    key(input::Key::Escape);
    frames(getTransitionFrames());
    EXPECT_EQ(countEvents("mode:close"), 1U);

    click(*gui, "mode");
    frames(2);
    gui->set("mode", {{"visible", false}});
    frames(2);
    EXPECT_EQ(countEvents("mode:open"), 2U);
    EXPECT_EQ(countEvents("mode:close"), 2U);
}

// A node that a scroll brings into its view and takes out of it tells both, once each, while it draws all the time.
TEST_F(NodeEventTest, ReportsWhenAScrollBringsANodeIntoItsView) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "height": 200, "children": [{"kind": "column", "children": [{"kind": "card", "id": "first", "height": 100}, {"kind": "spacer", "height": 600}, {"kind": "card", "id": "last", "height": 100}]}]}]})", {{"first", {Notice::EnterView, Notice::LeaveView}}, {"last", {Notice::EnterView, Notice::LeaveView, Notice::Hide}}});
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:enterView"}));

    clearEvents();
    gui->command(getUi().getContext(), "page", "scrollTo", {{"offset", 600}, {"animated", false}});
    frames(4);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:leaveView", "last:enterView"}));

    clearEvents();
    gui->set("last", {{"visible", false}});
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"last:leaveView", "last:hide"}));
}

// A node tells its first place and then one place for each change, however many nodes moved it, and a handler that changes the node itself ends once the place stays. Scrolling and a transform move only how it draws.
TEST_F(NodeEventTest, ReportsThePlaceThatTheLayoutGivesANode) {
    // clang-format off
    auto gui = mountListening(R"({"kind": "scroll", "id": "area", "width": 400, "height": 300, "anchor": "topLeft", "children": [{"kind": "column", "children": [
        {"kind": "card", "id": "above", "width": 200, "height": 40},
        {"kind": "card", "id": "card", "width": 200, "height": 100},
        {"kind": "card", "id": "below", "width": 200, "height": 900}
    ]}]})", {{"card", {Notice::Layout}}});
    // clang-format on
    // clang-format off
    const auto expectPlace = [&] {
        const math::Rect2D place = getUi().getContext().toDesign(getBounds(*gui, "card"));
        EXPECT_EQ(getLastEvent().value, (core::Json{{"x", place.x}, {"y", place.y}, {"width", place.width}, {"height", place.height}}));
    };
    // clang-format on
    EXPECT_EQ(getEventNames(), std::vector<std::string>{"card:layout"});
    expectPlace();

    clearEvents();
    gui->set("above", {{"height", 60}});
    gui->set("card", {{"height", 120}});
    frames(5);
    EXPECT_EQ(getEventNames(), std::vector<std::string>{"card:layout"});
    expectPlace();

    clearEvents();
    getComponent(*gui, "card").getTransform()->offset = {12.0F, 0.0F};
    wheel(getBounds(*gui, "card").getCenter(), -1.0F);
    frames(kSettleFrames);
    EXPECT_EQ(countEvents("card:layout"), 0U);

    // The handler keeps the card at one height.
    // clang-format off
    const core::Connection following = getUi().events.connect([](Gui& source, const NodeEvent& event) {
        if (event.is<Component::LaidOut>()) {
            source.set("card", {{"height", 90}});
        }
    });
    // clang-format on
    gui->set("above", {{"height", 180}});
    frames(6);
    EXPECT_EQ(countEvents("card:layout"), 2U);
    EXPECT_FLOAT_EQ(findLastEvent("layout").value.at("height").get<float>(), 90.0F);

    // A node that nobody listens to any longer tells nothing.
    clearEvents();
    gui->listen("card", Notice::Layout, false);
    gui->set("above", {{"height", 20}});
    frames(3);
    EXPECT_EQ(countEvents("card:layout"), 0U);
}

// A finger that lifts takes the pointer with it, so the button it tapped clicks once and stops being hovered.
TEST_F(NodeEventTest, EndsTheHoverWhenAFingerLifts) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "tapped", "text": "Tap"}]})", {{"tapped", {Notice::Hover}}});
    const math::Vec2 center = getBounds(*gui, "tapped").getCenter();
    touch(platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(platform::Event::Type::TouchEnded, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("tapped:click"), 1U);
    EXPECT_EQ(findLastEvent("hover").value, (core::Json{{"hovered", false}, {"device", "touch"}}));
}

// A finger that travels past the slop in the frame it lifts is a flick, and a finger that the system cancels never lifted, so neither clicks the button under it.
TEST_F(NodeEventTest, NeverClicksAButtonAFingerFlickedOrTheSystemCancelled) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "wide", "text": "Wide", "width": 600, "height": 200}]})");
    const math::Vec2 center = getBounds(*gui, "wide").getCenter();

    touch(platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(platform::Event::Type::TouchMoved, 1, center + math::Vec2{80.0F, 0.0F});
    touch(platform::Event::Type::TouchEnded, 1, center + math::Vec2{80.0F, 0.0F});
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 0U);

    touch(platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(platform::Event::Type::TouchCancelled, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 0U);

    touch(platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(platform::Event::Type::TouchEnded, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 1U);
}

TEST_F(NodeEventTest, ReportsThePointerOverANode) {
    const std::vector<Notice> pointing{Notice::Hover, Notice::Press, Notice::Drag, Notice::Release, Notice::Scroll};
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200, "children": [{"kind": "button", "id": "inner", "text": "Inner"}]}, {"kind": "label", "id": "away", "text": "Away"}]})", {{"card", pointing}, {"inner", {Notice::Press}}});
    const math::Rect2D card = getBounds(*gui, "card");
    const math::Vec2 inside = getBounds(*gui, "inner").getCenter();
    const math::Vec2 outside = getBounds(*gui, "away").getCenter();

    pointer(platform::Event::Type::MouseMove, inside);
    frames(2);
    EXPECT_EQ(findLastEvent("hover").value, (core::Json{{"hovered", true}, {"device", "mouse"}}));

    // Every listening node under the pointer reports the press.
    clearEvents();
    pointer(platform::Event::Type::MouseDown, inside);
    frames(2);
    EXPECT_EQ(countEvents("card:press"), 1U);
    EXPECT_EQ(countEvents("inner:press"), 1U);
    EXPECT_EQ(findLastEvent("press").value, atRest({{"x", toDesign(inside).x}, {"y", toDesign(inside).y}, {"button", "left"}, {"clicks", 1}, {"item", ""}}, "mouse"));

    // The press follows the pointer out of the node until it lets go.
    pointer(platform::Event::Type::MouseMove, inside + math::Vec2{30.0F, 0.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("drag").value, atRest({{"x", toDesign(inside).x + 30.0F}, {"y", toDesign(inside).y}, {"deltaX", 30.0F}, {"deltaY", 0.0F}, {"button", "left"}}, "mouse"));
    pointer(platform::Event::Type::MouseMove, outside);
    frames(2);
    EXPECT_EQ(findLastEvent("hover").value, (core::Json{{"hovered", false}, {"device", "mouse"}}));
    pointer(platform::Event::Type::MouseUp, outside);
    frames(2);
    EXPECT_EQ(findLastEvent("release").value, atRest({{"x", toDesign(outside).x}, {"y", toDesign(outside).y}, {"button", "left"}, {"inside", false}, {"cancelled", false}}, "mouse"));

    clearEvents();
    pointer(platform::Event::Type::MouseMove, card.getCenter());
    frames();
    pointer(platform::Event::Type::MouseDown, card.getCenter(), input::MouseButton::Right);
    frames(2);
    pointer(platform::Event::Type::MouseUp, card.getCenter(), input::MouseButton::Right);
    frames(2);
    EXPECT_EQ(findLastEvent("press").value.at("button"), "right");
    EXPECT_EQ(findLastEvent("release").value.at("inside"), true);
    EXPECT_EQ(countEvents("card:drag"), 0U);

    // Two steps of the wheel scroll by two lines of the theme.
    scroll(card.getCenter(), {0.0F, -2.0F});
    EXPECT_EQ(findLastEvent("scroll").value, (core::Json{{"deltaX", 0.0F}, {"deltaY", -128.0F}}));

    // A disabled node and the nodes inside it report nothing of the pointer, and the button inside only loses the focus.
    clearEvents();
    gui->set("card", {{"enabled", false}});
    click(card.getCenter());
    click(inside);
    scroll(card.getCenter(), {0.0F, 1.0F});
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"inner:blur"}));
}

// A pen that hovers above a node moves over it with what it reports, and a pen that touches the node presses, drags and lifts with its pressure, tilts and turn, while the node never hears a move during its own press.
TEST_F(NodeEventTest, HandsWhatAPenReportsToTheNodeUnderIt) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Hover, Notice::Move, Notice::Press, Notice::Drag, Notice::Release}}});
    const math::Vec2 center = getBounds(*gui, "card").getCenter();
    const math::Vec2 aside = center + math::Vec2{20.0F, 10.0F};

    pen(platform::Event::Type::MouseMove, center, {.tilt = {0.25F, -0.5F}, .rotation = 1.0F});
    frames(2);
    pen(platform::Event::Type::MouseMove, aside, {.tilt = {0.25F, -0.5F}, .rotation = 1.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("hover").value, (core::Json{{"hovered", true}, {"device", "pen"}}));
    const core::Json hovered = findLastEvent("move").value;
    EXPECT_EQ(hovered.at("x"), toDesign(aside).x);
    EXPECT_EQ(hovered.at("hovering"), true);
    EXPECT_EQ(hovered.at("device"), "pen");
    EXPECT_EQ(hovered.at("tiltY"), -0.5F);
    EXPECT_EQ(hovered.at("rotation"), 1.0F);

    clearEvents();
    pen(platform::Event::Type::TouchBegan, aside, {.pressure = 0.25F});
    frames(2);
    pen(platform::Event::Type::TouchMoved, center, {.pressure = 0.75F, .tilt = {0.5F, 0.0F}});
    frames(2);
    pen(platform::Event::Type::TouchEnded, center, {});
    frames(2);
    EXPECT_EQ(countEvents("card:move"), 0U);
    EXPECT_EQ(findLastEvent("press").value.at("device"), "pen");
    EXPECT_EQ(findLastEvent("press").value.at("pressure"), 0.25F);
    EXPECT_EQ(findLastEvent("drag").value.at("pressure"), 0.75F);
    EXPECT_EQ(findLastEvent("drag").value.at("tiltX"), 0.5F);
    EXPECT_EQ(findLastEvent("release").value.at("device"), "pen");
}

// The press, the drag and the release of a node come from the pointer of the UI, which reports the distance of the drag.
TEST_F(NodeEventTest, ReportsAPressADragAndARelease) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Press, Notice::Drag, Notice::Release}}});
    const math::Vec2 center = getBounds(*gui, "card").getCenter();
    const math::Vec2 moved = center + math::Vec2{30.0F, 0.0F};
    pointer(platform::Event::Type::MouseMove, center);
    frames(2);

    clearEvents();
    pointer(platform::Event::Type::MouseDown, center);
    frames(2);
    pointer(platform::Event::Type::MouseMove, moved);
    frames(2);
    pointer(platform::Event::Type::MouseUp, moved);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:press", "card:drag", "card:release"}));
    EXPECT_EQ(findLastEvent("drag").value.at("deltaX"), 30.0F);
}

// A press and a release that come between two frames report the press and then the release a frame later, as the button of the node clicks over the same two frames.
TEST_F(NodeEventTest, ReportsAPressAndAReleaseOfOneFrameInTwoFrames) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Press, Notice::Release}}});
    const math::Vec2 center = getBounds(*gui, "card").getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    frames(2);

    clearEvents();
    pointer(platform::Event::Type::MouseDown, center);
    pointer(platform::Event::Type::MouseUp, center);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:press"}));
    frames();
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:press", "card:release"}));
}

TEST_F(NodeEventTest, LetsGoOfThePointerWhenANodeStopsDrawing) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Hover, Notice::Press, Notice::Release, Notice::Hide}}});
    const math::Vec2 center = getBounds(*gui, "card").getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    frames();
    pointer(platform::Event::Type::MouseDown, center);
    frames(2);
    clearEvents();
    gui->set("card", {{"visible", false}});
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:hover", "card:release", "card:hide"}));
    EXPECT_EQ(findLastEvent("release").value.at("inside"), false);
    pointer(platform::Event::Type::MouseUp, center);
    frames(2);
    EXPECT_EQ(countEvents("card:release"), 1U);
}

TEST_F(NodeEventTest, KeepsThePressesOfTouchButtonsToThemselves) {
    auto gui = mountListening(R"({"kind": "touchButton", "id": "jump", "action": "jump", "width": 160, "height": 160})", {{"jump", {Notice::Press, Notice::Release}}});
    click(*gui, "jump");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"jump:press", "jump:release"}));
    EXPECT_TRUE(findLastEvent("press").value.empty());
}

} // namespace haylen::ui
