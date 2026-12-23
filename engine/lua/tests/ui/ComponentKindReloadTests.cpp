#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/platform/DevelopmentSession.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

// The reload of a module that adds a component kind builds the tree of the nodes that show again in the GUI that stays, with the values of their properties and the focus inside them, and a kind that declares other parts restarts the app.
TEST(ComponentKindReloadTest, KeepsTheNodesOfAKindThatAReloadAddsAgain) {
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

} // namespace haylen::lua::ui
