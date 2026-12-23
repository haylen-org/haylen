#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaFixture.hpp"
#include "support/RecordingNativeViews.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

class GuiReloadTest : public ::testing::Test {
  protected:
    // A module that mounts its GUI as it runs, which the reload of the module unmounts and runs again, with the text of its second button and a native view of a map.
    [[nodiscard]] static std::string hud(const std::string& second) {
        // clang-format off
        return R"(
            local ui = require('haylen.ui')
            hud = ui.mount(ui.column{gap = 0,
                ui.button{id = 'first', text = 'First'},
                ui.button{id = 'second', text = ')" + second + R"('},
                ui.textField{id = 'name', value = 'Hello world', width = 300},
                ui.scroll{id = 'page', height = 200, ui.column{gap = 0,
                    ui.label{id = 'top', text = 'Top', height = 300},
                    ui.label{text = 'Bottom', height = 300},
                }},
                ui.nativeView{id = 'map', plugin = 'maps', view = 'map', width = 200, height = 100},
            }, {placement = 'screen'})
            return {}
        )";
        // clang-format on
    }

    // Reloads the module of the GUI with the text of its second button.
    void reload(const std::string& second) {
        fixture.package().setFile("source/hud.lua", test::TestFiles::bytes(hud(second)));
        const std::vector<std::string> changed{"source/hud.lua"};
        fixture.developmentSession().addChanges(changed, 1);
        fixture.frames(4);
    }

    // The native views of the platform, which show the map of the GUI.
    [[nodiscard]] static std::shared_ptr<test::RecordingNativeViews> makeViews() {
        auto made = std::make_shared<test::RecordingNativeViews>();
        made->addView("map");
        return made;
    }

    std::shared_ptr<test::RecordingNativeViews> views = makeViews();
    test::LuaFixture fixture{{{"source/main.lua", "require('hud')"}, {"source/hud.lua", hud("Second")}}, nullptr, {.development = true, .nativeViews = views}};
};

// The reload of a module that mounts a GUI builds the GUI again, and the new GUI keeps the focus and the scroll that the person left in the old one.
TEST_F(GuiReloadTest, KeepsTheFocusAndTheScrollOfAGuiThatAReloadBuildsAgain) {
    fixture.frames(2);
    fixture.runLua("hud:command('second', 'focus') hud:command('page', 'scrollTo', {offset = 150}) before = hud");
    fixture.frames(10);
    const std::string scrolled = fixture.lua("return hud:bounds('top').y");
    ASSERT_EQ(fixture.lua("return require('haylen.ui').focused().id"), "second");

    reload("Second again");

    EXPECT_EQ(fixture.lua("return tostring(hud ~= before) .. ' ' .. hud:get('second').text"), "true Second again");
    EXPECT_EQ(fixture.lua("local focus = require('haylen.ui').focused() return tostring(focus.gui == hud) .. ' ' .. focus.id"), "true second");
    EXPECT_EQ(fixture.lua("return hud:bounds('top').y"), scrolled);
}

// The reload of a module that mounts a GUI keeps the field that the person edits, with the text that the person selected, which the platform still edits.
TEST_F(GuiReloadTest, KeepsTheFieldBeingEditedWithItsSelectionThroughAReload) {
    fixture.device().setNativeTextInput(true);
    haylen::platform::headless::TextInput& input = fixture.device().getPlatformTextInput();
    fixture.frames(2);
    fixture.runLua("hud:command('name', 'focus')");
    fixture.frames(2);
    ASSERT_TRUE(input.isEditing());
    ASSERT_FALSE(input.getPublished().empty());

    const haylen::platform::TextInput::Field edited = input.getPublished().back();
    haylen::platform::Event edit;
    edit.type = haylen::platform::Event::Type::TextEdited;
    edit.textEdit = {.field = edited.id, .revision = edited.revision, .text = "Hello world", .selectionStart = 6, .selectionEnd = 11};
    fixture.engine().handleEvent(edit);
    fixture.frames(2);

    reload("Second again");
    EXPECT_EQ(fixture.lua("local focus = require('haylen.ui').focused() return tostring(focus.gui == hud) .. ' ' .. focus.id"), "true name");
    EXPECT_TRUE(input.isEditing());
    ASSERT_FALSE(input.getPublished().empty());
    const haylen::platform::TextInput::Field& kept = input.getPublished().back();
    EXPECT_EQ(kept.text, "Hello world");
    EXPECT_EQ(kept.selectionStart, 6);
    EXPECT_EQ(kept.selectionEnd, 11);
}

// The reload of a module that adds a component kind builds the tree of the nodes that show again in the GUI that stays, with the values of their properties and the focus inside them, and a kind that declares other parts restarts the app.
TEST_F(GuiReloadTest, KeepsTheNodesOfAKindThatAReloadAddsAgain) {
    const auto card = [](const std::string& mark, const std::string& parts) { return "require('haylen.ui').addComponent('profileCard', {parts = " + parts + ", properties = {title = 'Nobody'}, build = function(card) return require('haylen.ui').button{id = 'open', text = card.title .. '" + mark + "'} end}) return {}"; };
    test::LuaFixture app{{{"source/main.lua", "require('card') ui = require('haylen.ui') gui = ui.mount(ui.column{ui.profileCard{id = 'card', title = 'Ada'}}, {placement = 'screen'}) runs = 1"}, {"source/card.lua", card("!", "{'badge'}")}}, nullptr, {.development = true}};
    // clang-format off
    const auto edit = [&app](const std::string& source, int revision) {
        app.package().setFile("source/card.lua", test::TestFiles::bytes(source));
        const std::vector<std::string> changed{"source/card.lua"};
        app.developmentSession().addChanges(changed, revision);
        app.frames(4);
    };
    // clang-format on
    app.frames(2);
    app.runLua("gui:set('card', {title = 'Grace'}) gui:command('open', 'focus')");
    app.frames(2);
    ASSERT_EQ(app.lua("return gui:get('open').text .. ' ' .. ui.focused().id"), "Grace! open");

    edit(card("?", "{'badge'}"), 1);
    EXPECT_EQ(app.lua("return gui:get('open').text .. ' ' .. ui.focused().id .. ' ' .. runs"), "Grace? open 1");

    app.runLua("runs = 2");
    edit(card("?", "{'badge', 'photo'}"), 2);
    EXPECT_EQ(app.lua("return tostring(runs)"), "1");
}

// The reload of a module that mounts a GUI keeps the native view of its node, which the platform goes on showing without making it again.
TEST_F(GuiReloadTest, KeepsTheNativeViewOfAGuiThatAReloadBuildsAgain) {
    fixture.frames(2);
    ASSERT_EQ(views->getViews().size(), 1U);
    const test::RecordingNativeViews::View& view = views->getLast();
    ASSERT_TRUE(view.getFrame().visible);

    reload("Second again");

    EXPECT_EQ(views->getViews().size(), 1U);
    EXPECT_FALSE(view.isReleased());
    EXPECT_TRUE(view.getFrame().visible);
    EXPECT_EQ(fixture.lua("return tostring(hud:node('map') ~= nil)"), "true");
}

} // namespace haylen::lua::ui
