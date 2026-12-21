#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsCharacter3DLuaTest, WalksStandsAndReportsItsGround) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        body = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
        crouched = physics3d.newCompound({{shape = physics3d.newCapsule(1.0, 0.3), position = {0, 0.5, 0}}})
        hero = world:addCharacter({shape = body, position = {0, 1, 0}, stepHeight = 0.3})
        for step = 1, 60 do world:step(1 / 60) end
        landed = hero.onGround
        hero.velocity = {2, 0, 0}
        for step = 1, 60 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local ground = hero:ground() return string.format('%s %s %s %.1f %.1f', tostring(landed), ground.state, tostring(ground.body == floor), hero.position.x, hero.velocity.x)"), "true onGround true 2.0 2.0");
    EXPECT_EQ(fixture.lua("return tostring(hero:switchShape(crouched)) .. ' ' .. tostring(hero.shape.volume == crouched.volume) .. string.format(' %.1f %.1f', hero.stepHeight, hero.padding)"), "true true 0.3 0.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() hero.padding = 1 end) return tostring(ok)"), "false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addCharacter, world, {}) return message:match('A 3D character.*')"), "A 3D character needs the option \"shape\", such as \"physics3d.newCapsule(1.8, 0.3)\".");
    EXPECT_EQ(fixture.lua("hero:destroy() local ok, message = pcall(function() return hero.position end) return tostring(hero.valid) .. ' ' .. message:match('The 3D.*')"), "false The 3D character was destroyed.");
}

TEST(PhysicsCharacter3DLuaTest, HasABodyUnlessItsOptionsTurnItOff) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        shape = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
        hero = world:addCharacter({shape = shape, category = 4})
        ghost = world:addCharacter({shape = shape, position = {3, 0, 0}, innerShape = false})
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local hit = world:raycast(m.ray3d({0, 1, 5}, {0, 0, -1}, 10)) return string.format('%s %s %d %s', tostring(hit.body == hero.body), hero.body.type, hero.body.category, tostring(ghost.body))"), "true kinematic 4 nil");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(hero.body.destroy, hero.body) return message:match('The body.*')"), "The body of a 3D character belongs to the character. Change it through the character.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addCharacter, world, {shape = shape, innerShape = true}) return message:match('The option.*')"), "The option \"innerShape\" of a 3D character takes a shape, or false for a character without a body.");
}

} // namespace haylen::lua::physics3d
