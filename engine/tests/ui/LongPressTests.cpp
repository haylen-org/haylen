#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class LongPressTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Type = platform::Event::Type;

    // Mounts a GUI whose listed nodes hear long presses, besides presses and releases.
    std::shared_ptr<Gui> mountListening(const std::string& json, const std::vector<std::string>& ids) {
        std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(json), Placement::Screen);
        for (const std::string& id : ids) {
            for (const Component::Notice notice : {Component::Notice::Press, Component::Notice::Release, Component::Notice::LongPress}) {
                gui->listen(id, notice, true);
            }
        }

        getUi().mount(gui, 0);
        frames(2);
        return gui;
    }

    // Runs the frames of a long press, with some to spare.
    void rest() {
        frames(static_cast<int>(getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);
    }

    void holdFinger(math::Vec2 point) {
        touch(Type::TouchBegan, 1, point);
        rest();
        touch(Type::TouchEnded, 1, point);
        frames(3);
    }

    void holdMouse(math::Vec2 point) {
        pointer(Type::MouseMove, point);
        frames();
        pointer(Type::MouseDown, point);
        rest();
        pointer(Type::MouseUp, point);
        frames(2);
    }

    void send(Type type, input::Key key) {
        platform::Event event;
        event.type = type;
        event.key = key;
        getFixture().handleEvent(event);
    }

    void holdKey(input::Key key) {
        send(Type::KeyDown, key);
        rest();
        send(Type::KeyUp, key);
        frames(2);
    }

    // The names of the events besides those of the focus, which every press of a control also causes.
    [[nodiscard]] std::vector<std::string> heard() const {
        std::vector<std::string> names = getEventNames();
        std::erase_if(names, [](const std::string& name) { return name.ends_with(":focus") || name.ends_with(":blur"); });
        return names;
    }

    using Names = std::vector<std::string>;
};

// A press that rests is a long press of every device and then no click, while a shorter one still clicks once.
TEST_F(LongPressTest, RestsOnAButtonInsteadOfClickingIt) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}]})", {"save"});
    const math::Vec2 center = getBounds(*gui, "save").getCenter();
    holdFinger(center);
    EXPECT_EQ(heard(), (Names{"save:press", "save:longPress", "save:release"}));
    EXPECT_EQ(findLastEvent("longPress").value.at("device"), "touch");
    EXPECT_EQ(findLastEvent("longPress").value.at("button"), "left");

    clearEvents();
    holdMouse(center);
    EXPECT_EQ(heard(), (Names{"save:press", "save:longPress", "save:release"}));
    EXPECT_EQ(findLastEvent("longPress").value.at("device"), "mouse");

    clearEvents();
    click(center);
    EXPECT_EQ(heard(), (Names{"save:press", "save:click", "save:release"}));
}

// A right button that rests, a pointer that travels and a node that nobody listens to give no long press, so the button clicks as ever.
TEST_F(LongPressTest, NeedsALeftPressAtRestAndAListener) {
    auto gui = mountListening(R"({"kind": "column", "gap": 20, "children": [{"kind": "button", "id": "save", "text": "Save", "width": 400}, {"kind": "button", "id": "plain", "text": "Plain"}]})", {"save"});
    const math::Vec2 center = getBounds(*gui, "save").getCenter();
    pointer(Type::MouseMove, center);
    frames();
    pointer(Type::MouseDown, center, input::MouseButton::Right);
    rest();
    pointer(Type::MouseUp, center, input::MouseButton::Right);
    frames(2);
    EXPECT_EQ(countEvents("save:longPress"), 0U);

    pointer(Type::MouseDown, center);
    frames(2);
    pointer(Type::MouseMove, center + math::Vec2{60.0F, 0.0F});
    rest();
    pointer(Type::MouseUp, center + math::Vec2{60.0F, 0.0F});
    frames(2);
    EXPECT_EQ(countEvents("save:longPress"), 0U);

    holdMouse(getBounds(*gui, "plain").getCenter());
    EXPECT_EQ(countEvents("plain:click"), 1U);
}

// Quick clicks in one place count, and each one clicks at once.
TEST_F(LongPressTest, CountsTheClicksThatFollowEachOther) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}, {"kind": "list", "id": "files", "width": 200, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}]}]})", {"save", "files"});
    const math::Vec2 center = getBounds(*gui, "save").getCenter();
    for (const int clicks : {1, 2, 3}) {
        click(center);
        EXPECT_EQ(countEvents("save:click"), static_cast<std::size_t>(clicks));
        EXPECT_EQ(findLastEvent("click").value.at("clicks"), clicks);
        EXPECT_EQ(findLastEvent("press").value.at("clicks"), clicks);
    }

    frames(60);
    click(center);
    EXPECT_EQ(findLastEvent("click").value.at("clicks"), 1);

    // Two clicks of one frame each, as a slow device hands them, count too.
    frames(60);
    for (int count = 0; count < 2; ++count) {
        pointer(Type::MouseDown, center);
        pointer(Type::MouseUp, center);
        frames();
    }

    frames(3);
    EXPECT_EQ(findLastEvent("click").value.at("clicks"), 2);

    // A row says which one the double click opened.
    const math::Rect2D list = getBounds(*gui, "files");
    const math::Vec2 row{list.getCenter().x, list.y + list.height * 0.75F};
    click(row);
    click(row);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "b");
    EXPECT_EQ(findLastEvent("select").value.at("clicks"), 2);
    EXPECT_EQ(findLastEvent("press").value.at("item"), "b");
}

// Rows, tabs, segments and the items of a collection name what the press rests on.
TEST_F(LongPressTest, NamesTheItemUnderThePress) {
    struct Case {
        std::string_view json;
        math::Vec2 share;
        std::string_view item;
    };

    // clang-format off
    const std::vector<Case> cases{
        {R"({"kind": "list", "id": "node", "width": 200, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}]})", {0.5F, 0.75F}, "b"},
        {R"({"kind": "table", "id": "node", "width": 300, "columns": [{"text": "Name"}], "rows": [{"id": "a", "cells": ["A"]}, {"id": "b", "cells": ["B"]}]})", {0.5F, 0.9F}, "b"},
        {R"({"kind": "tree", "id": "node", "width": 200, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}]})", {0.5F, 0.75F}, "b"},
        {R"({"kind": "segmentedControl", "id": "node", "width": 200, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}]})", {0.75F, 0.5F}, "b"},
        {R"({"kind": "radioGroup", "id": "node", "width": 200, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}]})", {0.5F, 0.9F}, "b"},
        {R"({"kind": "tabs", "id": "node", "width": 300, "height": 200, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}], "children": [{"kind": "label", "text": "One"}, {"kind": "label", "text": "Two"}]})", {0.02F, 0.05F}, "a"},
        {R"({"kind": "slotGrid", "id": "node", "columns": 2, "slots": [{"id": "a"}, {"id": "b"}]})", {0.8F, 0.5F}, "b"},
    };
    // clang-format on
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.json);
        clearEvents();
        auto gui = mountListening(R"({"kind": "column", "align": "start", "children": [)" + std::string(entry.json) + "]}", {"node"});
        const math::Rect2D bounds = getBounds(*gui, "node");
        holdFinger({bounds.x + bounds.width * entry.share.x, bounds.y + bounds.height * entry.share.y});
        ASSERT_EQ(countEvents("node:longPress"), 1U);
        EXPECT_EQ(findLastEvent("longPress").value.at("item").get<std::string>(), entry.item);
        EXPECT_EQ(countEvents("node:select") + countEvents("node:change"), 0U);
        EXPECT_TRUE(getUi().unmount(*gui));
        frames(2);
    }
}

// The innermost node that wants a long press takes it: a button inside a card before the card, and the card for a button that does not listen, which then never clicks.
TEST_F(LongPressTest, GoesToTheInnermostListener) {
    const std::string json = R"({"kind": "column", "children": [{"kind": "card", "id": "card", "padding": 20, "children": [{"kind": "button", "id": "own", "text": "Own"}, {"kind": "button", "id": "plain", "text": "Plain"}]}]})";
    auto gui = mountListening(json, {"card", "own"});
    holdFinger(getBounds(*gui, "own").getCenter());
    EXPECT_EQ(countEvents("own:longPress"), 1U);
    EXPECT_EQ(countEvents("card:longPress"), 0U);

    clearEvents();
    holdFinger(getBounds(*gui, "plain").getCenter());
    EXPECT_EQ(countEvents("card:longPress"), 1U);
    EXPECT_EQ(countEvents("plain:click"), 0U);
}

// Accept held on a control with a listener is the long press, a shorter one clicks as it goes up, also one that goes down and up in one frame, and the control shows its press from the start. A control without a listener clicks as accept goes down.
TEST_F(LongPressTest, HoldsAcceptForALongPress) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}, {"kind": "button", "id": "plain", "text": "Plain"}]})", {"save"});
    clearEvents();
    send(Type::KeyDown, input::Key::Enter);
    frames(2);
    EXPECT_TRUE(getComponent(*gui, "save").getInteraction().has(InteractionState::State::Pressed));
    EXPECT_EQ(countEvents("save:click"), 0U);
    rest();
    EXPECT_EQ(countEvents("save:longPress"), 1U);
    EXPECT_FALSE(findLastEvent("longPress").value.contains("device"));
    rest();
    send(Type::KeyUp, input::Key::Enter);
    frames(2);
    EXPECT_EQ(heard(), (Names{"save:longPress"}));

    clearEvents();
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(heard(), (Names{"save:click"}));
    EXPECT_EQ(findLastEvent("click").value.at("clicks"), 1);

    clearEvents();
    send(Type::KeyDown, input::Key::Enter);
    send(Type::KeyUp, input::Key::Enter);
    frames(4);
    EXPECT_EQ(heard(), (Names{"save:click"}));

    clearEvents();
    button(input::GamepadButton::South);
    frames(2);
    EXPECT_EQ(heard(), (Names{"save:click"}));

    gui->command(getUi().getContext(), "plain", "focus", core::Json::object());
    frames(2);
    clearEvents();
    send(Type::KeyDown, input::Key::Enter);
    frames(2);
    EXPECT_EQ(countEvents("plain:click"), 1U);
    send(Type::KeyUp, input::Key::Enter);
    frames(2);
}

// Accept that the window loses with its focus clicks nothing.
TEST_F(LongPressTest, PressesNothingWhenTheWindowLosesTheFocus) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}]})", {"save"});
    clearEvents();
    send(Type::KeyDown, input::Key::Enter);
    frames(2);
    platform::Event lost;
    lost.type = Type::FocusLost;
    getFixture().handleEvent(lost);
    frames(3);
    EXPECT_EQ(countEvents("save:click") + countEvents("save:longPress"), 0U);
}

// A text field keeps accept for itself inside a card that listens, so it starts to edit as accept goes down and the card hears nothing.
TEST_F(LongPressTest, LeavesAcceptToTheControlsThatUseIt) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "children": [{"kind": "textField", "id": "name", "autofocus": true}]}]})", {"card"});

    // A field that takes the focus edits at once, and escape ends that and leaves the focus on it.
    key(input::Key::Escape);
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "name"));
    ASSERT_EQ(getUi().getContext().getItems().getActive(), 0U);
    clearEvents();
    send(Type::KeyDown, input::Key::Enter);
    frames(2);
    EXPECT_NE(getUi().getContext().getItems().getActive(), 0U);
    rest();
    send(Type::KeyUp, input::Key::Enter);
    frames(2);
    EXPECT_EQ(countEvents("card:longPress"), 0U);
}

// The menu key is the long press where no context menu lies around the focus, and opens the menu where one does.
TEST_F(LongPressTest, ComesFromTheMenuKeyWithoutAContextMenu) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}, {"kind": "contextMenu", "id": "menu", "items": [{"id": "copy", "text": "Copy"}], "children": [{"kind": "button", "id": "file", "text": "File"}]}]})", {"save", "file"});
    clearEvents();
    key(input::Key::Menu);
    frames(2);
    EXPECT_EQ(countEvents("save:longPress"), 1U);

    gui->command(getUi().getContext(), "file", "focus", core::Json::object());
    frames(2);
    key(input::Key::Menu);
    frames(2);
    EXPECT_EQ(countEvents("file:longPress"), 0U);
    EXPECT_FALSE(getUi().getContext().getFocus().getOverlays().isEmpty());
}

// A finger that rests on a text inside a context menu opens the menu, a menu that listens reports the long press too, and the mouse that rests opens nothing.
TEST_F(LongPressTest, LivesTogetherWithAContextMenu) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "contextMenu", "id": "menu", "items": [{"id": "copy", "text": "Copy"}], "children": [{"kind": "label", "id": "text", "text": "Hold this text"}]}]})", {"menu"});
    const math::Vec2 center = getBounds(*gui, "text").getCenter();
    const OverlayCollector& overlays = getUi().getContext().getFocus().getOverlays();
    holdMouse(center);
    EXPECT_EQ(countEvents("menu:longPress"), 1U);
    EXPECT_TRUE(overlays.isEmpty());

    clearEvents();
    holdFinger(center);
    EXPECT_EQ(countEvents("menu:longPress"), 1U);
    EXPECT_FALSE(overlays.isEmpty());
}

// A draggable node that listens lifts as its press rests and reports it, with the mouse as with a finger, and the drag goes on from there.
TEST_F(LongPressTest, LiftsADraggableNodeThatListens) {
    auto gui = mountListening(R"({"kind": "column", "align": "start", "gap": 40, "children": [{"kind": "card", "id": "letter", "width": 120, "height": 80, "draggable": true, "dragType": "mail"}, {"kind": "card", "id": "box", "width": 200, "height": 120, "accepts": ["mail"]}]})", {"letter"});
    gui->listen("box", Component::Notice::Drop, true);
    const math::Vec2 from = getBounds(*gui, "letter").getCenter();
    const math::Vec2 to = getBounds(*gui, "box").getCenter();
    pointer(Type::MouseMove, from);
    frames();
    pointer(Type::MouseDown, from);
    rest();
    EXPECT_EQ(countEvents("letter:longPress"), 1U);
    EXPECT_TRUE(getUi().getDrag().isDragged());
    pointer(Type::MouseMove, to);
    frames(2);
    pointer(Type::MouseUp, to);
    frames(3);
    EXPECT_EQ(countEvents("box:drop"), 1U);
}

// A slider claims its pointer at once and still reports the press that rests on it, once.
TEST_F(LongPressTest, ReportsTheRestOnAControlThatClaimsThePointer) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "slider", "id": "volume", "width": 300, "value": 0.5}]})", {"volume"});
    const math::Vec2 center = getBounds(*gui, "volume").getCenter();
    touch(Type::TouchBegan, 1, center);
    rest();
    rest();
    EXPECT_EQ(countEvents("volume:longPress"), 1U);
    touch(Type::TouchEnded, 1, center);
    frames(2);
}

// A card that listens takes the focus so the keyboard and a screen reader reach it, besides a card whose button already takes it, and its element offers the long press by name.
TEST_F(LongPressTest, ReachesANodeThatIsNoControl) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "card", "id": "photo", "width": 200, "height": 100, "accessibilityLabel": "Photo"}, {"kind": "card", "id": "row", "children": [{"kind": "button", "id": "open", "text": "Open"}]}]})", {"photo", "row"});
    key(input::Key::Tab);
    clearEvents();
    holdKey(input::Key::Enter);
    EXPECT_EQ(heard(), (Names{"photo:longPress"}));
    key(input::Key::Tab);
    clearEvents();
    holdKey(input::Key::Enter);
    EXPECT_EQ(heard(), (Names{"row:longPress"}));
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "photo"));
}

} // namespace haylen::ui
