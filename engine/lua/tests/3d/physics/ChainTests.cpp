#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

class Chain3DLuaTest : public ::testing::Test {
  protected:
    test::LuaFixture fixture;
};

TEST_F(Chain3DLuaTest, HoldsLightLinksAtTheirLengthUnderAHeavyWeightWithItsTethers) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        weight = world:addBody({shape = physics3d.newSphere(0.25), position = {0, 1.65, 0}, mass = 20})
        chain = world:addChain({start = {0, 5.5, 0}, ['end'] = {0, 1.9, 0}, links = 12, shape = physics3d.newBox({0.06, 0.3, 0.06}), mass = 0.2, pinStart = true, endBody = weight})
        loosePlace = nodes.newWorld()
        loose = physics3d.world(loosePlace)
        looseWeight = loose:addBody({shape = physics3d.newSphere(0.25), position = {0, 1.65, 0}, mass = 20})
        looseChain = loose:addChain({start = {0, 5.5, 0}, ['end'] = {0, 1.9, 0}, links = 12, shape = physics3d.newBox({0.06, 0.3, 0.06}), mass = 0.2, pinStart = true, endBody = looseWeight})
        looseChain.tethered = false
        for step = 1, 120 do
            world:step(1 / 60)
            loose:step(1 / 60)
        end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%d %.2f %.2f %s %s', chain.linkCount, chain.linkLength, chain.length, tostring(chain.tethered), tostring(looseChain.tethered))"), "12 0.30 3.60 true false");
    EXPECT_EQ(fixture.lua("return string.format('%s %s', tostring(chain.stretch < 0.05), tostring(looseChain.stretch > 0.1))"), "true true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f', chain:joint(1).type, chain:joint(13).first == chain:link(12), chain:link(1).mass)"), "point true 0.2");
}

TEST_F(Chain3DLuaTest, RaisesOnBadOptionsAndOnceItIsGone) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        free = world:addChain({start = {0, 2, 0}, ['end'] = {1, 2, 0}, links = 2})
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return tostring(free:joint(1))"), "nil");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() free.tethered = true end) return message:match('This 3D chain.*')"), "This 3D chain was made without tethers, or hangs free, so it has none to turn on or off.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addChain, world, {links = 0}) return message:match('A 3D chain.*')"), "A 3D chain needs from 1 to 4096 \"links\", and it has 0.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addChain, world, {knots = 3}) return message:match('Unknown.*')"), "Unknown option \"knots\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(free.link, free, 3) return message:match('the link.*')"), "the link is outside the chain)");
    EXPECT_EQ(fixture.lua("free:destroy() local ok, message = pcall(function() return free.stretch end) return string.format('%s %s %d', tostring(free.valid), message:match('The 3D chain.*'), world.bodyCount)"), "false The 3D chain was destroyed. 0");
}

} // namespace haylen::lua::physics3d
