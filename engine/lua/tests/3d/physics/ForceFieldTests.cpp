#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(ForceField3DTest, FloatsBodiesOnWavesCurrentsAndExclusions) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place)
        wood = physics3d.newBox({1, 1, 1}, {density = 500})
        crate = world:addBody({shape = wood, position = {0, 0, 0}, sleepEnabled = false})
        dry = world:addBody({shape = wood, position = {10, -1, 0}})
        sea = world:addForceField({
            kind = 'buoyancy', position = {0, -5, 0}, size = {60, 10, 60}, linearDrag = 0.5, angularDrag = 0.05,
            waves = {{direction = {1, 0}, wavelength = 20, amplitude = 0.6, steepness = 0.3}},
            flowMap = {1, 0, 1, 0, 1, 0, 1, 0}, flowMapColumns = 2,
            exclusions = {{position = {10, -2, 0}, size = {4, 4, 4}}},
        })
        for step = 1, 120 do world:step(1 / 60) end
        sunk = dry.y
        for step = 1, 120 do world:step(1 / 60) end
        point, normal, velocity = sea:surface({3, 0, -2})
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("local height = sea.waves:sample({3, -2}, sea.time) return string.format('%.3f %.3f %.2f', math.abs(point.y - height), sea.time, sea.waves.maxHeight)"), "0.000 4.000 0.60");
    EXPECT_EQ(fixture.lua("return string.format('%s %s', tostring(crate.x > 0.5), tostring(sunk < -2))"), "true true");
    EXPECT_EQ(fixture.lua("sea.time = 0 sea.waves = {} local point = sea:surface({0, 3, 0}) return string.format('%.2f %.2f', sea.time, point.y)"), "0.00 0.00");
    EXPECT_EQ(fixture.lua("return tostring(sea:contains({0, -1, 0})) .. ' ' .. tostring(sea:contains({0, 1, 0})) .. ' ' .. tostring(sea:contains({100, -1, 0}))"), "true false false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addForceField, world, {kind = 'buoyancy', size = {1, 1, 1}, flowMap = {1, 0, 1}}) return message:match('The flow.*')"), "The flow map of a 3D force field takes two numbers for each place, the velocity along \"x\" and \"z\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addForceField, world, {kind = 'buoyancy', size = {1, 1, 1}, exclusions = {{depth = 1}}}) return message:match('Unknown.*')"), "Unknown option \"depth\".");
}

// The boxes of the exclusions follow their bodies, so the water surface of a render world keeps a dry hold where the physics keeps it.
TEST(ForceField3DTest, ReadsTheBoxesOfItsExclusionsWhereTheyLieNow) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        hull = world:addBody({shape = physics3d.newBox({2, 1, 1}, {density = 500}), position = {4, 3, 0}})
        sea = world:addForceField({kind = 'buoyancy', position = {0, -5, 0}, size = {60, 10, 60}, exclusions = {{position = {0, -2, 0}, size = {4, 2, 6}}, {body = hull, position = {0.5, 0.25, 0}, size = {1, 0.5, 0.8}}}})
        boxes = sea:exclusionBoxes()
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("local hold = boxes[2] return string.format('%d %.2f %.2f %.2f %.2f %s', #boxes, hold.center.x, hold.center.y, hold.halfExtents.x, boxes[1].halfExtents.z, tostring(hold:contains({4.6, 3.25, 0})))"), "2 4.50 3.25 0.50 3.00 true");
    EXPECT_EQ(fixture.lua("hull.position = {-4, 3, 0} return string.format('%.2f', sea:exclusionBoxes()[2].center.x)"), "-3.50");
    EXPECT_EQ(fixture.lua("hull:destroy() return #sea:exclusionBoxes()"), "1");
}

// An app moves the dry hold of a boat and changes the current of a river while they live, by the list and the map that made them.
TEST(ForceField3DTest, ChangesItsExclusionsAndItsFlowMapWhileItLives) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        world = physics3d.world(nodes.newWorld())
        hull = world:addBody({shape = physics3d.newBox({2, 1, 1}, {density = 500}), position = {4, 3, 0}})
        river = world:addForceField({kind = 'buoyancy', position = {0, -5, 0}, size = {60, 10, 60}, exclusions = {{position = {0, -2, 0}, size = {4, 2, 6}}}})
        list = river.exclusions
        list[1].size = {2, 2, 2}
        list[2] = {body = hull, size = {1, 0.5, 0.8}}
        river.exclusions = list
        river:setFlowMap({1, 0, 3, 0}, 2)
        _, _, west = river:surface({-30, 0, 0})
        _, _, east = river:surface({30, 0, 0})
        river:setFlowMap(nil)
        _, _, still = river:surface({30, 0, 0})
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("local held = river.exclusions return string.format('%d %.1f %s %.1f', #held, held[1].size.x, tostring(held[2].body == hull), held[2].size.y)"), "2 2.0 true 0.5");
    EXPECT_EQ(fixture.lua("return string.format('%.1f %.1f %.1f', west.x, east.x, still.x)"), "1.0 3.0 0.0");
    EXPECT_EQ(fixture.lua("local held = river.exclusions hull:destroy() river.exclusions = held return #river.exclusions"), "1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(river.setFlowMap, river, {1, 0, 3, 0}, 3) return message:match('The flow.*')"), "The flow map of a 3D force field holds finite velocities that fill rows of \"flowMapColumns\" each.");
}

} // namespace haylen::lua::physics3d
