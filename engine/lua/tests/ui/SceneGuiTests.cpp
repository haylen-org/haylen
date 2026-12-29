#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "runtime/headless/Device.hpp"
#include "support/DrawingScene.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordingEffect.hpp"
#include "ui/GuiHost.hpp"

namespace haylen::lua::ui {

// A menu scene with a GUI of its own, which tests cover with another scene through transitions.
class SceneGuiTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    SceneGuiTest() {
        menu = std::make_shared<test::DrawingScene>([](haylen::core::Engine&) {});
        getEngine().getService<haylen::core::SceneManager>().push(menu);
        frames();
        gui = getUi().createGui(haylen::core::Json::parse(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "play", "text": "Play"}]})"), haylen::ui::Placement::Screen);
        getUi().mount(gui, {.scene = menu});
        frames(2);
    }

    // Whether the GUIs painted into a pane of the UI this frame.
    [[nodiscard]] bool hasDrawn(haylen::ui::Panes::Id id) {
        const haylen::ui::Panes::Pane* pane = getUi().getBackend().findPane(id);
        return pane != nullptr && !pane->commands.empty();
    }

    void push(float switchProgress, float exitProgress) {
        effect = std::make_shared<test::RecordingEffect>(switchProgress, exitProgress);
        getEngine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([](haylen::core::Engine&) {}), {.transition = {.duration = 1.0F, .effect = effect}});
    }

    [[nodiscard]] std::string getFocused() {
        return getFixture().lua("local focus = require('haylen.ui').focused() return focus and focus.id or 'none'");
    }

    // Ends the edit of a field with its return key, as the keyboard of the platform or the accept of a gamepad does.
    void submit(bool native) {
        if (!native) {
            button(haylen::input::GamepadButton::South);
        } else {
            const std::uint64_t field = getFixture().device().getPlatformTextInput().getPublished().back().id;
            getEngine().handleEvent({.type = haylen::platform::Event::Type::TextAction, .textEdit = {.field = field}, .textAction = haylen::platform::TextInput::Action::Submit});
        }

        frames(kTransitionFrames);
    }

    // The frames that the transitions of the scenes of the tests take, with some to spare.
    static constexpr int kTransitionFrames = 60;

    std::shared_ptr<test::DrawingScene> menu;
    std::shared_ptr<haylen::ui::Gui> gui;
    std::shared_ptr<test::RecordingEffect> effect;
};

TEST_F(SceneGuiTest, BindsAGuiToTheSceneThatOwnsItInLua) {
    // clang-format off
    getFixture().runLua(R"(
        local scene = require('haylen.scene')
        local ui = require('haylen.ui')
        local Menu = {}
        function Menu:enter() self.gui = ui.mount(ui.button{id = 'start', text = 'Start'}, {owner = self}) end
        menuScene = setmetatable({}, {__index = Menu})
        scene.push(menuScene)
    )");
    // clang-format on
    frames(3);
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
    getFixture().runLua("require('haylen.scene').push({})");
    frames(3);
    EXPECT_EQ(getFixture().lua("return tostring(menuScene.gui.mounted)"), "true");
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
}

// A player searches in a menu, whose return key opens a page that starts on a field, fills it and goes back, all with a gamepad, and moves on in the menu.
TEST_F(SceneGuiTest, MovesOnInAMenuWhoseSearchOpenedAPageOfFields) {
    // clang-format off
    getFixture().runLua(R"(
        local haylen = require('haylen')
        local scene = require('haylen.scene')
        local ui = require('haylen.ui')
        local Page = haylen.class('Page')
        function Page:enter()
            self.gui = ui.mount(ui.column{children = {
                ui.button{id = 'back', text = 'Back', onClick = function() scene.pop(transition) end},
                ui.textField{id = 'name', returnKey = 'next'},
                ui.textField{id = 'crew', returnKey = 'next'},
                ui.textField{id = 'harbor', returnKey = 'done'},
            }}, {owner = self})
            self.gui:command('name', 'focus')
        end
        local Search = haylen.class('Search')
        function Search:enter()
            self.gui = ui.mount(ui.column{children = {
                ui.textField{id = 'search', returnKey = 'search', onSubmit = function() scene.push(Page(), transition) end},
                ui.button{id = 'first', text = 'First'},
                ui.button{id = 'second', text = 'Second'},
            }}, {owner = self})
            self.gui:command('first', 'focus')
        end
        function openSearch(shown)
            transition = shown
            scene.clear()
            scene.push(Search())
        end
    )");
    // clang-format on
    for (const bool native : {false, true}) {
        for (const char* transition : {"nil", "{effect = 'fade', duration = 0.3}"}) {
            SCOPED_TRACE(std::string(native ? "The keyboard of the platform types, " : "The keys type, ") + transition);
            getFixture().device().setNativeTextInput(native);
            getFixture().runLua(std::string("openSearch(") + transition + ")");
            frames(kTransitionFrames);
            button(haylen::input::GamepadButton::DpadUp);
            if (getFocused() != "search") {
                button(haylen::input::GamepadButton::DpadUp);
            }

            ASSERT_EQ(getFocused(), "search");
            button(haylen::input::GamepadButton::South);
            frames(2);
            submit(native);
            for (const char* field : {"name", "crew", "harbor"}) {
                ASSERT_EQ(getFocused(), field);
                submit(native);
            }

            for (const char* above : {"crew", "name", "back"}) {
                button(haylen::input::GamepadButton::DpadUp);
                ASSERT_EQ(getFocused(), above);
            }

            button(haylen::input::GamepadButton::South);
            frames(kTransitionFrames);
            EXPECT_EQ(getFocused(), "search");
            button(haylen::input::GamepadButton::DpadDown);
            EXPECT_EQ(getFocused(), "first");
        }
    }
}

} // namespace haylen::lua::ui
