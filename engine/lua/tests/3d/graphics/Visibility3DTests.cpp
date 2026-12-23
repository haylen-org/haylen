#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// A guard wakes up while a camera sees it, told by the handle of its component and by the events of a component type of the script.
TEST(VisibilityBinding3DTest, HearsWhenANodeComesOnTheScreenAndLeavesIt) {
    test::LuaFixture fixture;
    ASSERT_TRUE(fixture.readShaders3D());
    // clang-format off
    fixture.runLua(R"(
        graphics3d = require('haylen.graphics3d')
        m = require('haylen.math')
        nodes = require('haylen.nodes')
        heard = {}
        nodes.addComponentType({
            name = 'guard',
            events = {visibility3d = {
                enter = function(self) heard[#heard + 1] = self.node.name .. ' wakes' end,
                exit = function(self) heard[#heard + 1] = self.node.name .. ' sleeps' end,
            }},
        })
        world = nodes.newWorld()
        node = require('haylen.nodes3d').tree(world):add({name = 'Guard', components = {visibility3d = {}, guard = {}}})
        visibility = graphics3d.visibility(node:component('visibility3d'))
        connection = visibility:on('enter', function() heard[#heard + 1] = 'enter' end)
        scenery = graphics3d.renderWorld(world)
        camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
        require('haylen.scene').push({render = function() graphics3d.render(scenery, camera) end})
    )");
    // clang-format on
    fixture.frames(4);
    EXPECT_EQ(fixture.lua("table.sort(heard) return table.concat(heard, ', ') .. ' ' .. tostring(visibility.onScreen) .. ' ' .. tostring(node:component('visibility3d'):get('onScreen'))"), "Guard wakes, enter true true");
    fixture.runLua("heard = {} node.position = m.vec3(0, 0, 50)");
    fixture.frames(4);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ') .. ' ' .. tostring(visibility.onScreen)"), "Guard sleeps false");
    EXPECT_NE(fixture.lua("visibility:on('seen', function() end)").find("The visibility of a node has no event \"seen\". Listen to \"enter\" or \"exit\"."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics3d
