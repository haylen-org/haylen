#include <gtest/gtest.h>

#include <string>

#include "support/BehaviorModel.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Casts the pointers of a script at a copy of the house of `test::BehaviorModel`, whose pane of glass that no pointer meets stands before its door.
class Pointer3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            graphics3d = require('haylen.graphics3d')
            m = require('haylen.math')
            world = require('haylen.nodes').newWorld()
            tree = require('haylen.nodes3d').tree(world)
            scenery = graphics3d.renderWorld(world)
            root = require('haylen.assets').load('house.glb'):instantiate(tree)
            component = root:addComponent('pointer3d')
            pointer = graphics3d.pointer(component)
            heard = {}
            function ray(x)
                return m.ray3d(m.vec3(x, 0.25, 5), m.vec3(0, 0, -1))
            end
        )");
        // clang-format on
        fixture.frames(2);
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture{test::BehaviorModel::getPackageFiles()};
};

// A click goes through the glass that the file marks as not selectable to the door behind it, reaches the listener with the node, the hit and the keys held as one table, and presses the door of the behavior graph too, until the component leaves the graph alone.
TEST_F(Pointer3DTest, HearsTheClicksAndFeedsTheGraphOfAModel) {
    // clang-format off
    fixture.runLua(R"(
        graphics3d.behavior(root:component('behavior3d')):on('door:pressed', function(event) heard[#heard + 1] = event.node .. ' ' .. event.controller end)
        owner = {}
        connection = pointer:on('click', function(event)
            heard[#heard + 1] = string.format('%s %s %d %.2f %.2f %s %s', event.node.name, event.device, event.clicks, event.point.z, event.distance, event.modifiers.shift, event.button)
        end, {owner = owner})
        function click(options)
            return tostring(scenery:point(ray(1.25), 'down', options)) .. ' ' .. tostring(pointer.pressed) .. ' ' .. tostring(scenery:point(ray(1.25), 'up', options))
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return click({device = 'pen', id = 2})"), "true true true");
    fixture.frames(2);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "Door pen 1 0.00 5.00 false left, /nodes/1 3");
    EXPECT_EQ(lua("return tostring(pointer.component == component) .. ' ' .. tostring(pointer.pressed) .. ' ' .. tostring(pointer.dragging)"), "true false false");

    EXPECT_EQ(lua("heard = {} component:set('feedsBehavior', false) connection:disconnect() return click()"), "true true true");
    fixture.frames(2);
    EXPECT_EQ(lua("return #heard"), "0");
    EXPECT_NE(lua("pointer:on('tap', function() end)").find("unknown value 'tap'"), std::string::npos);
    EXPECT_NE(lua("graphics3d.pointer(root:component('behavior3d'))").find("A pointer handle needs a \"pointer3d\" component."), std::string::npos);
    EXPECT_NE(lua("component:set('direction', m.vec3(0, 0, 0))").find("The direction of a \"pointer3d\" component"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics3d
