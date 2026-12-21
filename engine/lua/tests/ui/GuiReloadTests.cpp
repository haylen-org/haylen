#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/platform/DevelopmentSession.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

class GuiReloadTest : public ::testing::Test {
  protected:
    // A module that mounts its GUI as it runs, which the reload of the module unmounts and runs again, with the text of its second button.
    [[nodiscard]] static std::string hud(const std::string& second) {
        // clang-format off
        return R"(
            local ui = require('haylen.ui')
            hud = ui.mount(ui.column{gap = 0,
                ui.button{id = 'first', text = 'First'},
                ui.button{id = 'second', text = ')" + second + R"('},
                ui.scroll{id = 'page', height = 200, ui.column{gap = 0,
                    ui.label{id = 'top', text = 'Top', height = 300},
                    ui.label{text = 'Bottom', height = 300},
                }},
            }, {placement = 'screen'})
            return {}
        )";
        // clang-format on
    }

    test::LuaFixture fixture{{{"source/main.lua", "require('hud')"}, {"source/hud.lua", hud("Second")}}, nullptr, {.development = true}};
};

// The reload of a module that mounts a GUI builds the GUI again, and the new GUI keeps the focus and the scroll that the person left in the old one.
TEST_F(GuiReloadTest, KeepsTheFocusAndTheScrollOfAGuiThatAReloadBuildsAgain) {
    fixture.frames(2);
    fixture.runLua("hud:command('second', 'focus') hud:command('page', 'scrollTo', {offset = 150}) before = hud");
    fixture.frames(10);
    const std::string scrolled = fixture.lua("return hud:bounds('top').y");
    ASSERT_EQ(fixture.lua("return require('haylen.ui').focused().id"), "second");

    fixture.package().setFile("source/hud.lua", test::TestFiles::bytes(hud("Second again")));
    const std::vector<std::string> changed{"source/hud.lua"};
    fixture.developmentSession().addChanges(changed, 1);
    fixture.frames(4);

    EXPECT_EQ(fixture.lua("return tostring(hud ~= before) .. ' ' .. hud:get('second').text"), "true Second again");
    EXPECT_EQ(fixture.lua("local focus = require('haylen.ui').focused() return tostring(focus.gui == hud) .. ' ' .. focus.id"), "true second");
    EXPECT_EQ(fixture.lua("return hud:bounds('top').y"), scrolled);
}

} // namespace haylen::lua::ui
