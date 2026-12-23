#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

// Lua makes polygons and morphs, draws them with shapes, boxes and glass, asks them for a point and takes their outline as a path.
TEST(PolygonShape2DTest, MakesDrawsAndMeasuresPolygons) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics2d = require('haylen.graphics2d')
        star = graphics2d.newPolygon({kind = 'star', points = 4, innerRadius = 0.3, rounding = 0.1, innerRounding = 0.2, smoothing = 0.5, rotation = 0})
        arrow = graphics2d.newPolygon({kind = 'custom', rounding = 0.1, vertices = {{x = 0, y = 0}, {x = 1, y = 0.5, rounding = 0.3}, {x = 0, y = 1, smoothing = 1}}})
        morph = graphics2d.newMorph(star, {kind = 'circle'})
        path = arrow:trace({10, 20, 100, 50}, graphics2d.newPath())
        require('haylen.scene').push({render = function()
            graphics2d.beginScreen()
            graphics2d.drawShape({10, 10, 80, 80}, {polygon = star, color = '#FF3080FF', borderWidth = 2, borderColor = '#FFFFFFFF'})
            graphics2d.drawBox({100, 10, 80, 80}, {polygon = morph, background = {colors = {'#FFFF0000', '#FF0000FF'}, angle = 0.5}, shadows = {{y = 4, blur = 12, color = '#40000000'}}})
            graphics2d.drawGlass({200, 10, 80, 80}, {polygon = arrow, blur = 8})
            path:fill(0, 0, {color = '#FFFFFFFF'})
        end})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return tostring(star.morph) .. ' ' .. tostring(morph.morph) .. ' ' .. morph.progress"), "false true 0.0");
    EXPECT_EQ(fixture.lua("return tostring(star:contains({0, 0, 100, 100}, 50, 50)) .. ' ' .. tostring(star:contains({0, 0, 100, 100}, 15, 15))"), "true false");
    EXPECT_EQ(fixture.lua("morph.progress = 1 return tostring(morph:contains({0, 0, 100, 100}, 20, 20))"), "true");
    EXPECT_EQ(fixture.lua("local shape, closed = path:outlines(1) return #shape .. ' ' .. tostring(closed[1])"), "1 true");
    EXPECT_EQ(fixture.lua("for _, point in ipairs(path:outlines(1)[1]) do if point.x < 9.9 or point.x > 110.1 or point.y < 19.9 or point.y > 70.1 then return 'outside' end end return 'inside'"), "inside");
}

TEST(PolygonShape2DTest, TellsWhatAPolygonCannotTake) {
    test::LuaFixture fixture;
    fixture.runLua("graphics2d = require('haylen.graphics2d')");
    EXPECT_NE(fixture.lua("graphics2d.newPolygon({sides = 5})").find("Unknown option \"sides\"."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newPolygon({kind = 'blob'})").find("kind"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newPolygon({kind = 'custom', vertices = 5})").find("The option \"vertices\" of a polygon is a list of tables"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newMorph(5, {kind = 'circle'})").find("A polygon is a shape that \"graphics2d.newPolygon\" or \"graphics2d.newMorph\" made"), std::string::npos);

    // A draw takes only a made shape, so no frame builds the triangles of a polygon again.
    const std::string made = "The option \"polygon\" takes a shape that \"graphics2d.newPolygon\" or \"graphics2d.newMorph\" made.";
    EXPECT_NE(fixture.lua("graphics2d.beginScreen() graphics2d.drawShape({0, 0, 10, 10}, {polygon = {points = 5}})").find(made), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.beginScreen() graphics2d.drawBox({0, 0, 10, 10}, {polygon = 'star'})").find(made), std::string::npos);
}

} // namespace haylen::lua::graphics2d
