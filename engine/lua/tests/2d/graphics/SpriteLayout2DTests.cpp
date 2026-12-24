#include <gtest/gtest.h>

#include <string>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

TEST(SpriteLayout2DTest, DrawsAndUpdatesSpritesFromBuffersInLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        buffer = require('haylen.collections').newFloatBuffer(8)
        for index = 1, 8 do buffer[index] = index * 10 end
        batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
        batch:resize(4, {width = 3, height = 5})
        batch:writeFields(buffer, {'x', 'y'}, 2)
        local copy = require('haylen.collections').newFloatBuffer(4)
        batch:readFields(copy, {'width', 'rotation'}, 3)
        summary = batch:size() .. ' ' .. batch:get(2).x .. ',' .. batch:get(2).y .. ' ' .. batch:get(4).y .. ' ' .. batch:get(1).x .. ' ' .. copy[1] .. ',' .. copy[2] .. ',' .. copy[3]
        require('haylen.scene').push({render = function()
            graphics2d.beginScreen()
            graphics2d.drawBatch(graphics.whiteTexture(), buffer, {fields = {'x', 'y'}, width = 4, height = 4, color = '#FF8000'})
            batch:draw()
        end})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return summary"), "4 10.0,20.0 60.0 0.0 3.0,0.0,3.0");
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 8U);

    EXPECT_NE(fixture.lua("graphics2d.beginScreen() graphics2d.drawBatch(graphics.whiteTexture(), buffer, {width = 4})").find("needs the fields each sprite takes"), std::string::npos);
    EXPECT_NE(fixture.lua("batch:writeFields(buffer, {'x', 'depth'})").find("unknown value 'depth'"), std::string::npos);
    EXPECT_NE(fixture.lua("batch:writeFields(buffer, {})").find("at least one field"), std::string::npos);
    EXPECT_NE(fixture.lua("batch:writeFields(buffer, {'x', 'y', 'x'})").find("A sprite layout names each field once, and \"x\" comes twice."), std::string::npos);
    EXPECT_NE(fixture.lua("batch:writeFields(buffer, {'x'}, 0)").find("numbered from one"), std::string::npos);
    EXPECT_NE(fixture.lua("batch:resize(-1)").find("the count cannot be negative"), std::string::npos);
}

TEST(SpriteLayout2DTest, CopiesBodyTransformsAndParticlePositionsInBulk) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        buffer = require('haylen.collections').newFloatBuffer(7)
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld)
        bodies = world:newBodyList({world:addBody({position = {10, 20}, rotation = 0.5}), world:addBody({position = {-4, 8}})})
        world:readTransforms(bodies, buffer, 2)
        read = string.format('%g %g %.2f %g %g', buffer[2], buffer[3], buffer[4], buffer[5], buffer[6])
        buffer:set(1, {100, 200, 0, 300, 400, 1})
        world:writeTransforms(bodies, buffer)
        moved = string.format('%g %g %g %.2f', bodies[1].position.x, bodies[1].position.y, bodies[2].position.x, bodies[2].rotation)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return read"), "10 20 0.50 -4 8");
    EXPECT_EQ(fixture.lua("return moved"), "100 200 300 1.00");
    EXPECT_NE(fixture.lua("world:readTransforms(bodies, buffer, 3)").find("three floats for each body"), std::string::npos);
    EXPECT_NE(fixture.lua("bodies:add(physics2d.world(require('haylen.nodes').newWorld()):addBody())").find("This 2D body belongs to another 2D physics world."), std::string::npos);
    EXPECT_NE(fixture.lua("physics2d.world(require('haylen.nodes').newWorld()):readTransforms(bodies, buffer)").find("This list of bodies belongs to another 2D physics world."), std::string::npos);
    EXPECT_NE(fixture.lua("local gone = world:addBody() local held = world:newBodyList({gone}) gone:destroy() world:readTransforms(held, buffer)").find("live bodies of this world"), std::string::npos);
    EXPECT_NE(fixture.lua("local gone = world:addBody() gone:destroy() world:newBodyList({gone})").find("The 2D physics body was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("world:readTransforms(bodies, buffer, 9)").find("outside the buffer"), std::string::npos);

    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local particles2d = require('haylen.particles2d')
        local emitter = particles2d.newEmitter({texture = require('haylen.graphics').whiteTexture(), rate = 0, speed = {0, 0}})
        emitter.position = require('haylen.math').vec2(5, 6)
        emitter:burst(3)
        local positions = require('haylen.collections').newFloatBuffer(5)
        local count = emitter:readPositions(positions)
        return count .. ' ' .. positions[1] .. ',' .. positions[2] .. ' ' .. positions[5]
    )"), "2 5.0,6.0 0.0");
    // clang-format on
}

} // namespace haylen::lua::graphics2d
