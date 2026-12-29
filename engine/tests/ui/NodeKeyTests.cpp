#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/RecordedEvent.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class NodeKeyTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Names = std::vector<std::string>;

    // A panel that takes F2 and the menu action around a button with the focus.
    std::shared_ptr<Gui> mountPanel(bool focused = true) {
        const std::string button = focused ? R"({"kind": "button", "id": "save", "text": "Save", "autofocus": true})" : R"({"kind": "button", "id": "save", "text": "Save"})";
        std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "id": "panel", "keys": ["f2"], "actions": ["uiMenu"], "children": [)" + button + "]}");
        gui->listen("panel", Component::Notice::Key, true);
        gui->listen("panel", Component::Notice::Action, true);
        frames(2);
        clearEvents();
        return gui;
    }

    void sendKey(platform::Event::Type type, input::Key code) {
        platform::Event event;
        event.type = type;
        event.key = code;
        getEngine().handleEvent(event);
        frames();
    }

    // Holds a key with the key that the system pairs it with for the clipboard, long enough to repeat once.
    void sendClipboardKey(input::Key code) {
        const bool mac = getUi().getBackend().getSystem().getInfo().os == platform::SystemInfo::Os::MacOs;
        const input::KeyModifiers shortcut = mac ? input::KeyModifiers{.super = true} : input::KeyModifiers{.control = true};
        for (const bool repeat : {false, true}) {
            getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = code, .repeat = repeat, .modifiers = shortcut});
        }

        getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = code, .modifiers = shortcut});
        frames(2);
    }

    // The nodes that hear the keys that copy.
    [[nodiscard]] Names copy() {
        clearEvents();
        sendClipboardKey(input::Key::C);
        Names heard;
        for (const test::RecordedEvent& event : getEvents()) {
            if (event.name == "copy") {
                heard.push_back(event.id);
            }
        }

        return heard;
    }

    void tap(math::Vec2 point) {
        touch(platform::Event::Type::TouchBegan, 1, point);
        frames(2);
        touch(platform::Event::Type::TouchEnded, 1, point);
        frames(2);
    }
};

// A key that a node names reaches it from the control with the focus inside it, as it goes down and up.
TEST_F(NodeKeyTest, HearsItsKeysFromTheFocusInsideIt) {
    auto gui = mountPanel();
    ASSERT_TRUE(isFocused(*gui, "save"));

    key(input::Key::F2);
    EXPECT_EQ(getEventNames(), (Names{"panel:key", "panel:key"}));
    EXPECT_EQ(getLastEvent().value.at("key"), "f2");
    EXPECT_EQ(getLastEvent().value.at("down"), false);

    key(input::Key::F3);
    EXPECT_EQ(getEventNames().size(), 2U);
}

// The keys that copy, cut and paste on the system reach a node that listens from the focus inside it, once for a key that is held, a paste with the text of the clipboard. An empty clipboard, a node without a listener and a letter alone tell nothing.
TEST_F(NodeKeyTest, HearsTheClipboardFromTheFocusInsideIt) {
    auto gui = mountPanel();
    gui->listen("panel", Component::Notice::Copy, true);
    gui->listen("panel", Component::Notice::Paste, true);
    sendClipboardKey(input::Key::V);
    EXPECT_TRUE(getEventNames().empty());
    getFixture().device().writeClipboard("Three crates", [](platform::SystemAnswer) {});
    sendClipboardKey(input::Key::C);
    sendClipboardKey(input::Key::X);
    sendClipboardKey(input::Key::V);
    EXPECT_EQ(getEventNames(), (Names{"panel:copy", "panel:paste"}));
    EXPECT_EQ(getLastEvent().value.at("text"), "Three crates");
    key(input::Key::V);
    EXPECT_EQ(getEventNames().size(), 2U);
}

// A card that hears the clipboard and holds no control takes the focus by the command, Tab, a click and a finger, whose press shows no ring, while a card that hears only its presses is no stop of Tab and leaves the focus where it is.
TEST_F(NodeKeyTest, TakesTheFocusForTheClipboard) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "card", "id": "note", "width": 200, "height": 100}, {"kind": "card", "id": "plain", "width": 200, "height": 100}, {"kind": "column", "id": "board", "width": 200, "height": 100}, {"kind": "card", "id": "still", "width": 200, "height": 100, "focusable": false}]})");
    for (const char* id : {"note", "board", "still"}) {
        gui->listen(id, Component::Notice::Copy, true);
    }

    gui->listen("plain", Component::Notice::Press, true);
    gui->command(getUi().getContext(), "note", "focus", core::Json::object());
    frames(2);
    EXPECT_EQ(copy(), Names{"note"});
    key(input::Key::Tab);
    EXPECT_EQ(copy(), Names{"board"});
    EXPECT_TRUE(getUi().getFocus().isRingVisible());
    key(input::Key::Tab);
    EXPECT_EQ(copy(), Names{"note"});

    tap(getBounds(*gui, "board").getCenter());
    EXPECT_EQ(copy(), Names{"board"});
    EXPECT_FALSE(getUi().getFocus().isRingVisible());
    click(*gui, "note");
    EXPECT_EQ(copy(), Names{"note"});
    click(*gui, "plain");
    click(*gui, "still");
    EXPECT_EQ(copy(), Names{"note"});
}

// A node that the pointer drags hears the clipboard too, and the command, Tab and a click each give it the focus.
TEST_F(NodeKeyTest, GivesTheFocusToADraggableNodeThatCopies) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}, {"kind": "card", "id": "photo", "width": 200, "height": 100, "draggable": true}]})");
    gui->listen("photo", Component::Notice::Copy, true);
    gui->command(getUi().getContext(), "photo", "focus", core::Json::object());
    frames(2);
    EXPECT_EQ(copy(), Names{"photo"});

    click(*gui, "save");
    EXPECT_TRUE(copy().empty());
    key(input::Key::Tab);
    EXPECT_EQ(copy(), Names{"photo"});

    click(*gui, "save");
    click(*gui, "photo");
    EXPECT_EQ(copy(), Names{"photo"});
}

// A request for the focus that a node cannot take ends at once: that of a card out of the navigation and that of a board whose button has its place, which takes nothing once the button is gone.
TEST_F(NodeKeyTest, DropsARequestForTheFocusThatItCannotTake) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "card", "id": "note", "width": 200, "height": 100}, {"kind": "card", "id": "still", "width": 200, "height": 100, "focusable": false}, {"kind": "column", "id": "board", "width": 200, "height": 100, "children": [{"kind": "button", "id": "save", "text": "Save"}]}]})");
    for (const char* id : {"note", "still", "board"}) {
        gui->listen(id, Component::Notice::Copy, true);
    }

    gui->command(getUi().getContext(), "note", "focus", core::Json::object());
    frames(2);
    for (const char* id : {"still", "board"}) {
        SCOPED_TRACE(id);
        gui->command(getUi().getContext(), id, "focus", core::Json::object());
        frames(2);
        EXPECT_EQ(copy(), Names{"note"});
    }

    gui->set("save", {{"visible", false}});
    frames(2);
    EXPECT_EQ(copy(), Names{"note"});
}

// A screen reader finds a card that hears the clipboard by its label and may move the focus there, while the texts of one without a label stand for it.
TEST_F(NodeKeyTest, OffersTheFocusOfTheClipboardToScreenReaders) {
    getFixture().device().setAccessibilityTreeWanted(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "card", "id": "photo", "width": 200, "height": 100, "accessibilityLabel": "Photo"}, {"kind": "card", "id": "note", "children": [{"kind": "label", "text": "Meet at the harbor."}]}]})");
    gui->listen("photo", Component::Notice::Copy, true);
    gui->listen("note", Component::Notice::Copy, true);
    frames(3);

    const auto elements = getEngine().getAccessibility().getElements();
    ASSERT_EQ(elements.size(), 2U);
    EXPECT_EQ(elements[0].label, "Photo");
    EXPECT_EQ(elements[0].role, platform::AccessibilityElement::Role::Group);
    EXPECT_NE(elements[0].actions & platform::AccessibilityElement::Focus, 0U);
    EXPECT_EQ(elements[1].label, "Meet at the harbor.");
}

// A card inside an area that scrolls takes the focus from a tap, and a finger that scrolls from it leaves the focus where it is.
TEST_F(NodeKeyTest, LeavesTheFocusToAScrollThatStartsOnIt) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "width": 300, "height": 300, "children": [{"kind": "column", "children": [{"kind": "card", "id": "first", "width": 200, "height": 100}, {"kind": "card", "id": "second", "width": 200, "height": 100}, {"kind": "card", "id": "third", "width": 200, "height": 600}]}]}]})");
    gui->listen("first", Component::Notice::Copy, true);
    gui->listen("second", Component::Notice::Copy, true);
    gui->listen("area", Component::Notice::OffsetChange, true);
    gui->command(getUi().getContext(), "first", "focus", core::Json::object());
    frames(2);
    ASSERT_EQ(copy(), Names{"first"});

    const math::Vec2 second = getBounds(*gui, "second").getCenter();
    clearEvents();
    swipe(second, {second.x, second.y - 120.0F});
    EXPECT_GT(countEvents("area:offsetChange"), 0U);
    EXPECT_EQ(copy(), Names{"first"});
    tap({second.x, second.y - 100.0F});
    EXPECT_EQ(copy(), Names{"second"});
}

// The controls inside a card take the focus and the keys first: a card inside it that listens too and a field that edits, while the card hears the keys on its button, and a card over a play area takes the focus from it as a button does.
TEST_F(NodeKeyTest, LeavesTheClipboardToWhatLiesInsideIt) {
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "playArea", "id": "game", "width": 800, "height": 600}, {"kind": "column", "id": "board", "children": [{"kind": "button", "id": "save", "text": "Save"}, {"kind": "card", "id": "inner", "width": 200, "height": 100}, {"kind": "textField", "id": "code", "width": 200}]}]})");
    gui->listen("board", Component::Notice::Copy, true);
    gui->listen("inner", Component::Notice::Copy, true);
    frames(2);
    click(*gui, "save");
    EXPECT_TRUE(isFocused(*gui, "save"));
    EXPECT_EQ(copy(), Names{"board"});
    click(*gui, "inner");
    EXPECT_EQ(copy(), Names{"inner"});

    getFixture().device().setNativeTextInput(false);
    click(*gui, "code");
    frames(2);
    clearEvents();
    sendClipboardKey(input::Key::C);
    EXPECT_TRUE(getEventNames().empty());
}

TEST_F(NodeKeyTest, HearsNothingWithoutTheFocus) {
    auto gui = mountPanel(false);
    key(input::Key::F2);
    EXPECT_TRUE(getEventNames().empty());
}

// A node that takes enter keeps it from the navigation, so the focused control inside it does not press.
TEST_F(NodeKeyTest, TakesAKeyBeforeTheNavigation) {
    auto gui = mount(R"({"kind": "column", "id": "panel", "keys": ["enter"], "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}]})");
    gui->listen("panel", Component::Notice::Key, true);
    frames(2);
    clearEvents();

    key(input::Key::Enter);
    key(input::Key::Enter);
    EXPECT_EQ(getEventNames(), (Names{"panel:key", "panel:key", "panel:key", "panel:key"}));
}

// A key that goes down and up between two frames, as in an app of slow frames, stays with the node that took it too.
TEST_F(NodeKeyTest, TakesAKeyThatWentDownAndUpBetweenTwoFrames) {
    auto gui = mount(R"({"kind": "column", "id": "panel", "keys": ["enter"], "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}]})");
    gui->listen("panel", Component::Notice::Key, true);
    frames(2);
    clearEvents();

    getFixture().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Enter});
    getFixture().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::Enter});
    frames(3);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"panel:key", "panel:key"}));
}

// A navigation action that a node names reaches it before the focus, which then does not hear it.
TEST_F(NodeKeyTest, TakesAnActionBeforeTheFocus) {
    auto gui = mount(R"({"kind": "column", "id": "panel", "actions": ["uiAccept"], "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}]})");
    gui->listen("panel", Component::Notice::Action, true);
    frames(2);
    clearEvents();

    key(input::Key::Enter);
    key(input::Key::Enter);
    EXPECT_EQ(getEventNames(), (Names{"panel:action", "panel:action", "panel:action", "panel:action"}));
    EXPECT_EQ(getLastEvent().value.at("action"), "uiAccept");
}

// A node that hides while it holds a key hears it go up at once, and the release that follows reaches nobody.
TEST_F(NodeKeyTest, LetsGoOfAKeyWhenItsNodeHides) {
    auto gui = mountPanel();
    sendKey(platform::Event::Type::KeyDown, input::Key::F2);
    gui->set("panel", {{"visible", false}});
    frames(2);
    EXPECT_EQ(getEventNames(), (Names{"panel:key", "panel:key"}));
    EXPECT_EQ(getLastEvent().value.at("down"), false);

    sendKey(platform::Event::Type::KeyUp, input::Key::F2);
    EXPECT_EQ(getEventNames().size(), 2U);
}

// The game reads a key that a node holds as up, and hears it again once the focus leaves the node.
TEST_F(NodeKeyTest, KeepsItsKeysFromTheGame) {
    const std::shared_ptr<input::ActionMap> actions = getEngine().getService<input::ActionMaps>().getDefault();
    actions->load(core::Json::parse(R"({"actions": [{"name": "rename", "type": "button", "bindings": ["key:f2"]}]})"));
    auto gui = mountPanel();

    sendKey(platform::Event::Type::KeyDown, input::Key::F2);
    EXPECT_FALSE(actions->isDown("rename"));
    sendKey(platform::Event::Type::KeyUp, input::Key::F2);

    getUi().getFocus().clear();
    frames(2);
    sendKey(platform::Event::Type::KeyDown, input::Key::F2);
    EXPECT_TRUE(actions->isDown("rename"));
    sendKey(platform::Event::Type::KeyUp, input::Key::F2);
}

TEST_F(NodeKeyTest, RefusesUnknownKeysAndActions) {
    EXPECT_THROW(mount(R"({"kind": "column", "keys": ["notAKey"]})"), std::invalid_argument);
    EXPECT_THROW(mount(R"({"kind": "column", "actions": ["jump"]})"), std::invalid_argument);
    EXPECT_THROW(mount(R"({"kind": "column", "keys": "f2"})"), std::invalid_argument);
}

} // namespace haylen::ui
