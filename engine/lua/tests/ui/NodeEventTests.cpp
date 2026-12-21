#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/UiPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaUiFixture.hpp"
#include "ui/components/buttons/Button.hpp"

namespace haylen::lua::ui {

class NodeEventTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    using Notice = haylen::ui::Component::Notice;

    // Mounts a GUI whose listed nodes report the given events from the moment it mounts.
    std::shared_ptr<haylen::ui::Gui> mountListening(const std::string& json, const std::vector<std::pair<std::string, std::vector<Notice>>>& listening) {
        std::shared_ptr<haylen::ui::Gui> gui = getUi().createGui(haylen::core::Json::parse(json), haylen::ui::Placement::Screen);
        for (const auto& [id, notices] : listening) {
            for (const Notice notice : notices) {
                gui->listen(id, notice, true);
            }
        }

        getUi().mount(gui, 0);
        frames(2);
        return gui;
    }

    [[nodiscard]] std::ptrdiff_t countEvents(std::string_view entry) const {
        const std::vector<std::string> names = getEventNames();
        return std::ranges::count(names, entry);
    }

    // The interface reads the pointer in whole units, so a reported position is the design point of the whole unit under it.
    [[nodiscard]] haylen::math::Vec2 toDesign(haylen::math::Vec2 point) {
        return haylen::math::Vec2{std::floor(point.x), std::floor(point.y)} + getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin();
    }

    void scroll(haylen::math::Vec2 point, haylen::math::Vec2 steps) {
        pointer(haylen::platform::Event::Type::MouseMove, point);
        frames();
        haylen::platform::Event event;
        event.type = haylen::platform::Event::Type::MouseScroll;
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
    gui->replaceChildren("box", haylen::core::Json::parse(R"([{"kind": "card", "id": "fresh"}])"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:unmount"}));
    gui->listen("fresh", Notice::Mount, true);
    gui->listen("fresh", Notice::Unmount, true);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:unmount", "fresh:mount"}));

    // A node that leaves before its GUI drew never joined, so it reports neither.
    clearEvents();
    gui->replaceChildren("box", haylen::core::Json::parse(R"([{"kind": "card", "id": "brief"}])"));
    gui->listen("brief", Notice::Mount, true);
    gui->listen("brief", Notice::Unmount, true);
    gui->replaceChildren("box", haylen::core::Json::parse(R"([{"kind": "card", "id": "last"}])"));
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

// A finger that lifts takes the pointer with it, so the button it tapped clicks once and stops being hovered.
TEST_F(NodeEventTest, EndsTheHoverWhenAFingerLifts) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "tapped", "text": "Tap"}]})", {{"tapped", {Notice::Hover}}});
    const haylen::math::Vec2 center = getBounds(*gui, "tapped").getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("tapped:click"), 1);
    EXPECT_EQ(findLastEvent("hover").value, (haylen::core::Json{{"hovered", false}}));
}

// A finger that travels past the slop is a swipe and a finger that shares the screen is part of a pinch, so neither clicks the button it pressed, even when it lifts over the button, while a finger that stays taps it.
TEST_F(NodeEventTest, NeverClicksAButtonAFingerSwipedOrPinched) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "wide", "text": "Wide", "width": 600, "height": 200}]})");
    const haylen::math::Vec2 center = getBounds(*gui, "wide").getCenter();

    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);

    for (int step = 1; step <= 4; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, 1, center + haylen::math::Vec2{20.0F * static_cast<float>(step), 0.0F});
        frames();
    }

    touch(haylen::platform::Event::Type::TouchEnded, 1, center + haylen::math::Vec2{80.0F, 0.0F});
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 0);

    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchBegan, 2, center + haylen::math::Vec2{200.0F, 0.0F});
    frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, 2, center + haylen::math::Vec2{200.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchEnded, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 0);

    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchMoved, 1, center + haylen::math::Vec2{4.0F, 3.0F});
    frames();
    touch(haylen::platform::Event::Type::TouchEnded, 1, center + haylen::math::Vec2{4.0F, 3.0F});
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 1);
}

// A finger that travels past the slop in the frame it lifts is a flick, and a finger that the system cancels never lifted, so neither clicks the button under it.
TEST_F(NodeEventTest, NeverClicksAButtonAFingerFlickedOrTheSystemCancelled) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "wide", "text": "Wide", "width": 600, "height": 200}]})");
    const haylen::math::Vec2 center = getBounds(*gui, "wide").getCenter();

    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchMoved, 1, center + haylen::math::Vec2{80.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchEnded, 1, center + haylen::math::Vec2{80.0F, 0.0F});
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 0);

    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchCancelled, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 0);

    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, 1, center);
    frames(3);
    EXPECT_EQ(countEvents("wide:click"), 1);
}

// The popups of "haylen.imgui" keep the behavior of ImGui like its windows, so a finger that travels over the button it pressed still clicks it.
TEST_F(NodeEventTest, KeepsTheFingerOfAButtonInAnImmediatePopup) {
    // clang-format off
    getFixture().runLua(R"(
        local imgui = require('haylen.imgui')
        local scene = require('haylen.scene')
        clicks = 0
        local opened = false
        scene.push({ui = function()
            if imgui.beginWindow('Tool', {x = 20, y = 20, width = 500, height = 400}) then
                if not opened then
                    imgui.openPopup('menu')
                    opened = true
                end
                imgui.setNextWindowPos(40, 60, true)
                if imgui.beginPopup('menu') then
                    if imgui.button('Wide', 300, 120) then
                        clicks = clicks + 1
                    end
                    imgui.endPopup()
                end
            end
            imgui.endWindow()
        end})
    )");
    // clang-format on
    frames(3);

    const haylen::math::Vec2 press{80.0F, 110.0F};
    touch(haylen::platform::Event::Type::TouchBegan, 1, press);
    frames(2);

    for (int step = 1; step <= 4; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, 1, press + haylen::math::Vec2{20.0F * static_cast<float>(step), 0.0F});
        frames();
    }

    touch(haylen::platform::Event::Type::TouchEnded, 1, press + haylen::math::Vec2{80.0F, 0.0F});
    frames(3);
    EXPECT_EQ(getFixture().lua("return clicks"), "1");
}

// A control that follows the finger keeps it however far it travels.
TEST_F(NodeEventTest, KeepsTheFingerThatDragsASlider) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "slider", "id": "volume", "value": 0, "width": 600}]})");
    const haylen::math::Rect track = getBounds(*gui, "volume");
    touch(haylen::platform::Event::Type::TouchBegan, 1, {track.x + 4.0F, track.getCenter().y});
    frames(2);

    for (int step = 1; step <= 6; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, 1, {track.x + 4.0F + 50.0F * static_cast<float>(step), track.getCenter().y});
        frames();
    }

    touch(haylen::platform::Event::Type::TouchEnded, 1, {track.x + 304.0F, track.getCenter().y});
    frames(2);
    EXPECT_GT(findLastEvent("change").value["value"].get<double>(), 0.4);
}

TEST_F(NodeEventTest, ReportsThePointerOverANode) {
    const std::vector<Notice> pointing{Notice::Hover, Notice::Press, Notice::Drag, Notice::Release, Notice::Scroll};
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200, "children": [{"kind": "button", "id": "inner", "text": "Inner"}]}, {"kind": "label", "id": "away", "text": "Away"}]})", {{"card", pointing}, {"inner", {Notice::Press}}});
    const haylen::math::Rect card = getBounds(*gui, "card");
    const haylen::math::Vec2 inside = getBounds(*gui, "inner").getCenter();
    const haylen::math::Vec2 outside = getBounds(*gui, "away").getCenter();

    pointer(haylen::platform::Event::Type::MouseMove, inside);
    frames(2);
    EXPECT_EQ(findLastEvent("hover").value, (haylen::core::Json{{"hovered", true}}));

    // Every listening node under the pointer reports the press.
    clearEvents();
    pointer(haylen::platform::Event::Type::MouseDown, inside);
    frames(2);
    EXPECT_EQ(countEvents("card:press"), 1);
    EXPECT_EQ(countEvents("inner:press"), 1);
    EXPECT_EQ(findLastEvent("press").value, (haylen::core::Json{{"x", toDesign(inside).x}, {"y", toDesign(inside).y}, {"button", "left"}}));

    // The press follows the pointer out of the node until it lets go.
    pointer(haylen::platform::Event::Type::MouseMove, inside + haylen::math::Vec2{30.0F, 0.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("drag").value, (haylen::core::Json{{"x", toDesign(inside).x + 30.0F}, {"y", toDesign(inside).y}, {"deltaX", 30.0F}, {"deltaY", 0.0F}, {"button", "left"}}));
    pointer(haylen::platform::Event::Type::MouseMove, outside);
    frames(2);
    EXPECT_EQ(findLastEvent("hover").value, (haylen::core::Json{{"hovered", false}}));
    pointer(haylen::platform::Event::Type::MouseUp, outside);
    frames(2);
    EXPECT_EQ(findLastEvent("release").value, (haylen::core::Json{{"x", toDesign(outside).x}, {"y", toDesign(outside).y}, {"button", "left"}, {"inside", false}}));

    clearEvents();
    pointer(haylen::platform::Event::Type::MouseMove, card.getCenter());
    frames();
    pointer(haylen::platform::Event::Type::MouseDown, card.getCenter(), haylen::input::MouseButton::Right);
    frames(2);
    pointer(haylen::platform::Event::Type::MouseUp, card.getCenter(), haylen::input::MouseButton::Right);
    frames(2);
    EXPECT_EQ(findLastEvent("press").value.at("button"), "right");
    EXPECT_EQ(findLastEvent("release").value.at("inside"), true);
    EXPECT_EQ(countEvents("card:drag"), 0);

    // Two steps of the wheel scroll by two lines of the theme.
    scroll(card.getCenter(), {0.0F, -2.0F});
    EXPECT_EQ(findLastEvent("scroll").value, (haylen::core::Json{{"deltaX", 0.0F}, {"deltaY", -128.0F}}));

    // A disabled node and the nodes inside it report nothing of the pointer, and the button inside only loses the focus.
    clearEvents();
    gui->set("card", {{"enabled", false}});
    click(card.getCenter());
    click(inside);
    scroll(card.getCenter(), {0.0F, 1.0F});
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"inner:blur"}));
}

// The press, the drag and the release of a node come from the pointer of the UI alone, so a node reports them while Dear ImGui hears none of them.
TEST_F(NodeEventTest, ReportsAPressADragAndAReleaseThatImGuiNeverHears) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Press, Notice::Drag, Notice::Release}}});
    const haylen::math::Vec2 center = getBounds(*gui, "card").getCenter();
    const haylen::math::Vec2 moved = center + haylen::math::Vec2{30.0F, 0.0F};
    pointer(haylen::platform::Event::Type::MouseMove, center);
    frames(2);

    getUi().getBackend().makeCurrent();
    ImGui::GetIO().AppAcceptingEvents = false;
    clearEvents();
    pointer(haylen::platform::Event::Type::MouseDown, center);
    frames(2);
    pointer(haylen::platform::Event::Type::MouseMove, moved);
    frames(2);
    pointer(haylen::platform::Event::Type::MouseUp, moved);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:press", "card:drag", "card:release"}));
    EXPECT_EQ(findLastEvent("drag").value.at("deltaX"), 30.0F);
}

// A press and a release that come between two frames report the press and then the release a frame later, as the button of the node clicks over the same two frames.
TEST_F(NodeEventTest, ReportsAPressAndAReleaseOfOneFrameInTwoFrames) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Press, Notice::Release}}});
    const haylen::math::Vec2 center = getBounds(*gui, "card").getCenter();
    pointer(haylen::platform::Event::Type::MouseMove, center);
    frames(2);

    clearEvents();
    pointer(haylen::platform::Event::Type::MouseDown, center);
    pointer(haylen::platform::Event::Type::MouseUp, center);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:press"}));
    frames();
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:press", "card:release"}));
}

TEST_F(NodeEventTest, LetsGoOfThePointerWhenANodeStopsDrawing) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200}]})", {{"card", {Notice::Hover, Notice::Press, Notice::Release, Notice::Hide}}});
    const haylen::math::Vec2 center = getBounds(*gui, "card").getCenter();
    pointer(haylen::platform::Event::Type::MouseMove, center);
    frames();
    pointer(haylen::platform::Event::Type::MouseDown, center);
    frames(2);
    clearEvents();
    gui->set("card", {{"visible", false}});
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"card:hover", "card:release", "card:hide"}));
    EXPECT_EQ(findLastEvent("release").value.at("inside"), false);
    pointer(haylen::platform::Event::Type::MouseUp, center);
    frames(2);
    EXPECT_EQ(countEvents("card:release"), 1);
}

TEST_F(NodeEventTest, KeepsThePressesOfTouchButtonsToThemselves) {
    auto gui = mountListening(R"({"kind": "touchButton", "id": "jump", "action": "jump", "width": 160, "height": 160})", {{"jump", {Notice::Press, Notice::Release}}});
    click(*gui, "jump");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"jump:press", "jump:release"}));
    EXPECT_TRUE(findLastEvent("press").value.empty());
}

// A click reaches a C++ listener by its type and a Lua handler as the table of its fields, and once both heard a few clicks, a click costs no allocation more than a click on an empty spot.
// The keys and actions that a node names reach its handlers from the control with the focus inside it.
TEST_F(NodeEventTest, HandsTheKeysAndActionsOfANodeToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{id = 'panel', keys = {'f2'}, actions = {'uiMenu'},
            onKey = function(event) heard[#heard + 1] = event.key .. ':' .. tostring(event.down) end,
            onAction = function(event) heard[#heard + 1] = event.action .. ':' .. tostring(event.down) end,
            ui.button{id = 'save', text = 'Save', autofocus = true},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    key(haylen::input::Key::F2);
    key(haylen::input::Key::Menu);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "f2:true f2:false uiMenu:true uiMenu:false");
    EXPECT_EQ(getFixture().lua("return table.concat(page:get('panel').keys, ' ')"), "f2");
}

// The keyboard carries a node onto a node that accepts its type, and Lua hears the payload come over the target and drop on it.
TEST_F(NodeEventTest, HandsTheDropsOfANodeToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{padding = 20, gap = 20,
            ui.card{id = 'letter', width = 120, height = 80, draggable = true, dragType = 'mail'},
            ui.card{id = 'mailbox', width = 200, height = 120, accepts = {'mail'},
                onDragEnter = function(event) heard[#heard + 1] = 'enter:' .. event.type end,
                onDrop = function(event) heard[#heard + 1] = 'drop:' .. event.source .. ':' .. event.sourceItem end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getFixture().lua("page:command('letter', 'focus')");
    frames(2);
    key(haylen::input::Key::Enter);
    EXPECT_TRUE(getUi().getDrag().isCarried());
    getFixture().lua("page:command('mailbox', 'focus')");
    frames(2);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "enter:mail drop:letter:letter");
    EXPECT_EQ(getFixture().lua("return table.concat(page:get('mailbox').accepts, ' ')"), "mail");
}

TEST_F(NodeEventTest, DeliversAClickWithoutAllocating) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        clicks = 0
        page = ui.mount(ui.column{padding = 40, ui.button{id = 'play', text = 'Play', width = 300, height = 120, onClick = function(event)
            clicks = clicks + 1
            last = event.id .. ':' .. event.name
        end}}, {placement = 'screen'})
    )");
    // clang-format on
    std::size_t heard = 0;
    const haylen::core::Connection typed = getUi().on<haylen::ui::Button::Clicked>([&heard](haylen::ui::Gui&, const haylen::ui::NodeEvent&, const haylen::ui::Button::Clicked&) { ++heard; });
    frames(2);
    stopRecording();

    const haylen::math::Vec2 button = getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin() + haylen::math::Vec2{190.0F, 100.0F};
    const haylen::math::Vec2 empty = button + haylen::math::Vec2{600.0F, 400.0F};
    // clang-format off
    const auto measure = [this](haylen::math::Vec2 point) {
        for (int warm = 0; warm < 3; ++warm) {
            click(point);
        }

        const test::AllocationTracker tracker;
        for (int count = 0; count < 3; ++count) {
            click(point);
        }

        return tracker.getTotal();
    };
    // clang-format on

    const std::size_t idle = measure(empty);
    const std::size_t clicking = measure(button);
    EXPECT_EQ(heard, 6U);
    EXPECT_EQ(getFixture().lua("return clicks .. ' ' .. last"), "6 play:click");
    EXPECT_EQ(clicking, idle);
}

} // namespace haylen::lua::ui
