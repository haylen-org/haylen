#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

TEST(VectorAtlas2DTest, DrawsVectorImagesFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene')
        icon = graphics.newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><circle cx="8" cy="8" r="8" fill="currentColor"/></svg>')
        scene.push({render = function()
            graphics2d.beginScreen()
            for index = 1, 20 do
                graphics2d.drawVector(icon, index * 30, 100, {width = 8 + index * 4, height = 8 + index * 4, color = '#FF40C0FF', rotation = index * 0.1, layer = 1})
            end
            graphics2d.drawVector(icon, 10, 10)
        end})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("local stats = graphics2d.stats() return stats.sprites .. ' ' .. stats.drawCalls"), "21 1");

    EXPECT_NE(fixture.lua("graphics2d.beginScreen() graphics2d.drawVector(icon, 0, 0, {source = {0, 0, 4, 4}})").find("Unknown option \"source\""), std::string::npos);
}

} // namespace haylen::lua::graphics2d
