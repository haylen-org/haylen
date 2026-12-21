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
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class NodeKeyTest : public ::testing::Test, public test::UiFixture {
  protected:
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
};

// A key that a node names reaches it from the control with the focus inside it, as it goes down and up.
TEST_F(NodeKeyTest, HearsItsKeysFromTheFocusInsideIt) {
    auto gui = mountPanel();
    ASSERT_TRUE(isFocused(*gui, "save"));

    key(input::Key::F2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"panel:key", "panel:key"}));
    EXPECT_EQ(getLastEvent().value.at("key"), "f2");
    EXPECT_EQ(getLastEvent().value.at("down"), false);

    key(input::Key::F3);
    EXPECT_EQ(getEventNames().size(), 2U);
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
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"panel:key", "panel:key", "panel:key", "panel:key"}));
}

// A navigation action that a node names reaches it before the focus, which then does not hear it.
TEST_F(NodeKeyTest, TakesAnActionBeforeTheFocus) {
    auto gui = mount(R"({"kind": "column", "id": "panel", "actions": ["uiAccept"], "children": [{"kind": "button", "id": "save", "text": "Save", "autofocus": true}]})");
    gui->listen("panel", Component::Notice::Action, true);
    frames(2);
    clearEvents();

    key(input::Key::Enter);
    key(input::Key::Enter);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"panel:action", "panel:action", "panel:action", "panel:action"}));
    EXPECT_EQ(getLastEvent().value.at("action"), "uiAccept");
}

// A node that hides while it holds a key hears it go up at once, and the release that follows reaches nobody.
TEST_F(NodeKeyTest, LetsGoOfAKeyWhenItsNodeHides) {
    auto gui = mountPanel();
    sendKey(platform::Event::Type::KeyDown, input::Key::F2);
    gui->set("panel", {{"visible", false}});
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"panel:key", "panel:key"}));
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

    getUi().getBackend().makeCurrent();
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
