#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

// A script aims at a lever, a rectangle of its own around a node, and hears one table for each event, through the handle and through the component alike.
TEST(Pointer2DTest, HearsTheClicksOfAnAim) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics2d = require('haylen.graphics2d')
        m = require('haylen.math')
        world = require('haylen.nodes').newWorld()
        tree = require('haylen.nodes2d').tree(world)
        lever = tree:add({name = 'lever', x = 40, y = 20, components = {pointer2d = {shape = 'rect', size = {60, 30}, drag = 'axis', direction = {0, 1}}}})
        component = lever:component('pointer2d')
        pointer = graphics2d.pointer(component)
        heard = {}
        owner = {}
        pointer:on('click', function(event)
            heard[#heard + 1] = string.format('%s %s %d %d %.0f %.0f %s %s', event.node.name, event.device, event.id, event.clicks, event.point.x, event.point.y, event.modifiers.shift, event.button)
        end, {owner = owner})
        component:on('click', function(event) heard[#heard + 1] = event.node == lever end, {owner = owner})
        pointer:on('drag', function(event) heard[#heard + 1] = string.format('%.0f %.0f', event.travel.x, event.travel.y) end, {owner = owner})
        function aim(kind, x, y)
            return graphics2d.point(tree, m.vec2(x, y), kind, {device = 'pen', id = 2})
        end
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(aim('down', 50, 25)) .. ' ' .. tostring(pointer.pressed) .. ' ' .. tostring(aim('up', 50, 25))"), "true true true");
    EXPECT_EQ(fixture.lua("return #heard .. ' ' .. heard[1] .. ' ' .. tostring(heard[2])"), "2 lever pen 2 1 50 25 false left true");
    EXPECT_EQ(fixture.lua("return tostring(aim('down', 90, 25)) .. ' ' .. tostring(pointer.component == component)"), "false true");

    EXPECT_EQ(fixture.lua("heard = {} aim('down', 50, 25) aim('move', 80, 65) return tostring(pointer.dragging) .. ' ' .. heard[1] .. ' ' .. lever.y"), "true 0 40 60.0");
    EXPECT_EQ(fixture.lua("pointer:cancel() return tostring(pointer.dragging) .. ' ' .. lever.y"), "false 20.0");
    EXPECT_NE(fixture.lua("pointer:on('tap', function() end)").find("unknown value 'tap'"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.pointer(lever:addComponent('text2d'))").find("A pointer handle needs a \"pointer2d\" component."), std::string::npos);
    EXPECT_NE(fixture.lua("component:set('direction', m.vec2(0, 0))").find("The direction of a \"pointer2d\" component"), std::string::npos);
    EXPECT_NE(fixture.lua("component:set('snap', -1)").find("The \"snap\" of a \"pointer2d\" component"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics2d
