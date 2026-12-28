#include <gtest/gtest.h>

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/paint/Panes.hpp"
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
        getUi().mount(gui, 0, menu);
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

} // namespace haylen::lua::ui
