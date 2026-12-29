#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

TEST(SpriteData2DTest, DrawsBatchesOfSeveralTexturesFromLua) {
    test::LuaFixture fixture;
    fixture.lua("graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') small = graphics.newTexture(4, 4) large = graphics.newTexture(16, 16)");
    fixture.lua("crowd = graphics2d.newSpriteBatch({small, large}) crowd:add({x = 1}) crowd:add({x = 2, texture = 2, data = {0.5, 1}}) crowd:set(1, {data = {3}})");
    EXPECT_EQ(fixture.lua("local first, second = crowd:get(1), crowd:get(2) return first.texture .. ' ' .. first.data[1] .. ' ' .. first.width .. ' ' .. second.texture .. ' ' .. second.data[2] .. ' ' .. second.width"), "1 3.0 4.0 2 1.0 16.0");
    EXPECT_NE(fixture.lua("crowd:add({texture = 3})").find("A sprite draws from the texture 3 of its batch, which has 2 textures."), std::string::npos);
    EXPECT_NE(fixture.lua("crowd:add({data = {1, 2, 3, 4, 5}})").find("The data of a sprite holds up to 4 numbers, and this one has 5."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newSpriteBatch({small, graphics.newTexture(4, 4, {filter = 'nearest'})})").find("The textures of a sprite batch share their filter, wrap and mipmaps"), std::string::npos);

    // clang-format off
    fixture.lua(R"(
        collections = require('haylen.collections')
        buffer = collections.newFloatBuffer(6)
        buffer:set(1, 10, 1, 0.5, 20, 2, 0.25)
        scene = require('haylen.scene')
        scene.push({render = function()
            graphics2d.beginScreen()
            crowd:draw()
            graphics2d.drawBatch({small, large}, {{x = 1}, {x = 2, texture = 2, data = {1}}})
            graphics2d.drawBatch({small, large}, buffer, {fields = {'x', 'texture', 'data1'}, width = 4, height = 4})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local stats = graphics2d.stats() return stats.sprites .. ' ' .. stats.drawCalls"), "6 1");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics2d
