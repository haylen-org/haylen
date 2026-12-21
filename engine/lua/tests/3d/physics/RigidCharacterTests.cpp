#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsRigidCharacter3DLuaTest, StandsWalksAndReportsItsGroundAndBody) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        shape = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
        hero = world:addRigidCharacter({shape = shape, position = {0, 1, 0}, mass = 80, category = 2})
        for step = 1, 60 do world:step(1 / 60) end
        landed = hero.onGround
        for step = 1, 60 do
            hero.velocity = {2, hero.velocity.y, 0}
            world:step(1 / 60)
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local ground = hero:ground() return string.format('%s %s %s %.1f', tostring(landed), ground.state, tostring(ground.body == floor), hero.position.x)"), "true onGround true 2.0");
    EXPECT_EQ(fixture.lua("return string.format('%s %.0f %d %s', hero.body.type, hero.body.mass, hero.body.category, tostring(hero.shape.volume == shape.volume))"), "dynamic 80 2 true");
    EXPECT_EQ(fixture.lua("hero.maxSlopeAngle = 0.5 return string.format('%.1f', hero.maxSlopeAngle)"), "0.5");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addRigidCharacter, world, {}) return message:match('A 3D.*')"), "A 3D rigid character needs the option \"shape\", such as \"physics3d.newCapsule(1.8, 0.3)\".");
    EXPECT_EQ(fixture.lua("hero:destroy() local ok, message = pcall(function() return hero.position end) return tostring(hero.valid) .. ' ' .. message:match('The 3D.*')"), "false The 3D rigid character was destroyed.");
}

} // namespace haylen::lua::physics3d
