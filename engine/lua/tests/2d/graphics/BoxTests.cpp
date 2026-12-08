#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "haylen/core/Engine.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

class BoxLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("graphics2d = require('haylen.graphics2d')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs the Lua body inside a scene render callback for one frame and reports the first error.
    std::string render(const std::string& body) {
        lua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(function() " + body + " end) if not ok then renderError = message end end})");
        fixture.frames(1);
        return lua("return tostring(renderError)");
    }

    // Draws a box of the options on the screen for one frame and reports the first error.
    std::string draw(const std::string& options) {
        return render("graphics2d.beginScreen() graphics2d.drawBox({0, 0, 40, 40}, " + options + ")");
    }

    // Draws the body in every frame and returns what the frames after the first ones allocate.
    std::size_t measure(const std::string& body) {
        lua("require('haylen.scene').clear() require('haylen.scene').push({render = function() " + body + " end})");
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    }

    test::LuaFixture fixture;
};

// A box takes a background color or gradient, a border with its sides, one radius or four with two axes each, the shapes of its corners, shadows and an outline, and a plain rounded box draws as one shape.
TEST_F(BoxLuaTest, DrawsBoxesWithEveryOption) {
    // clang-format off
    const std::string body = R"(
        graphics2d.beginScreen()
        graphics2d.drawBox({10, 10, 120, 40}, {background = '#FF203040', radius = 12, border = {width = 2, color = '#FFFFFFFF'}, layer = 1})
        graphics2d.drawBox({10, 60, 120, 40}, {background = {colors = {'#FFFF0000', '#FF0000FF'}, angle = 0.5}, radius = {{20, 10}, 4, 0, {8, 16}}, cornerShape = {'round', 'cut', 'continuous', 6}})
        graphics2d.drawBox({10, 110, 60, 60}, {border = {width = 2, color = '#FFFFFFFF', style = 'dashed', align = 'center', dash = 6, gap = 3, bottom = {width = 4, color = '#FFFF0000'}, left = 0}})
        graphics2d.drawBox({200, 10, 80, 40}, {background = '#FFFFFFFF', radius = {12, 6}, cornerShape = 'superellipse', shadows = {{y = 4, blur = 12, color = '#40000000'}, {x = 1, blur = 4, spread = -1, inset = true}}, outline = {width = 2, color = '#FF3080FF', offset = 2, style = 'dotted'}})
        graphics2d.drawBox({200, 60, 80, 40}, {border = {width = 3, color = {kind = 'conic', stops = {{0, '#FFFF0000'}, {1, '#FF0000FF'}}}}})
        graphics2d.drawBox({0, 0, 8, 8})
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // The plain box is one shape, the box of a gradient three records, the dashed one two, the box with shadows and an outline eight, the border of a gradient three, and the box with nothing to show none.
    EXPECT_EQ(lua("local s = graphics2d.stats() return s.instances .. ' ' .. s.vertices .. ' ' .. s.sprites"), "17 0 0");
}

TEST_F(BoxLuaTest, NamesWhatABoxCannotTake) {
    EXPECT_NE(draw("{radii = 4}").find("Unknown option \"radii\"."), std::string::npos);
    EXPECT_NE(draw("{border = {thickness = 2}}").find("Unknown option \"thickness\"."), std::string::npos);
    EXPECT_NE(draw("{border = {top = {width = 2, style = 'solid'}}}").find("Unknown option \"style\"."), std::string::npos);
    EXPECT_NE(draw("{shadows = {{offsetX = 2}}}").find("Unknown option \"offsetX\"."), std::string::npos);
    EXPECT_NE(draw("{outline = {inset = true}}").find("Unknown option \"inset\"."), std::string::npos);
    EXPECT_NE(draw("{border = 2}").find("The option \"border\" of a box takes a table, such as {width = 2, color = '#FF202020'}."), std::string::npos);
    EXPECT_NE(draw("{border = {top = 'thick'}}").find("The side \"top\" of the border of a box takes a width or a table"), std::string::npos);
    EXPECT_NE(draw("{radius = {1, 2, 3}}").find("The option \"radius\" of a box takes one radius for every corner"), std::string::npos);
    EXPECT_NE(draw("{radius = {1, 2, {3}, 4}}").find("A corner of the option \"radius\" of a box takes a radius or a pair {x, y}"), std::string::npos);
    EXPECT_NE(draw("{cornerShape = {'cut', 'round'}}").find("The option \"cornerShape\" of a box takes one shape for every corner or four"), std::string::npos);
    EXPECT_NE(draw("{cornerShape = 'squircle'}").find("cornerShape"), std::string::npos);
    EXPECT_NE(draw("{border = {width = 1, style = 'wavy'}}").find("style"), std::string::npos);
    EXPECT_NE(draw("{shadows = {4}}").find("shadows"), std::string::npos);
    EXPECT_NE(draw("{outline = 2}").find("The option \"outline\" of a box takes a table"), std::string::npos);
    EXPECT_NE(draw("{radius = 4, cornerShape = 40}").find("A superellipse corner of a box needs an exponent from 1 to 32."), std::string::npos);
    EXPECT_NE(draw("{radius = -1}").find("A box needs corner radii of zero or more."), std::string::npos);
    EXPECT_NE(draw("{shadows = {{blur = -1}}}").find("A shadow of a box needs a blur of zero or more and a finite offset and spread."), std::string::npos);
    EXPECT_EQ(draw("{background = '#FFFFFFFF', layer = 2, sortOffset = 4}"), "nil");
}

// Boxes whose options a script keeps draw every frame without allocating, shadows included, once the storage of the renderer has grown.
TEST_F(BoxLuaTest, DrawsBoxesEveryFrameWithoutAllocating) {
    // clang-format off
    lua(R"(
        rects = {}
        for index = 1, 100 do
            rects[index] = {(index % 10) * 40, (index // 10) * 30, 36, 26}
        end
        card = {background = '#FFFFFFFF', radius = 10, shadows = {{y = 4, blur = 12, color = '#40000000'}}}
        tab = {background = '#FF4FA3E0', radius = {{16, 8}, {16, 8}, 0, 0}, border = {width = 2, color = '#FFFFFFFF', bottom = 0}}
        chip = {background = '#FF203040', radius = 12, cornerShape = 'continuous', outline = {width = 2, color = '#FF3080FF', offset = 2, style = 'dashed'}}
        styles = {card, tab, chip}
    )");
    // clang-format on
    const std::size_t empty = measure("");
    EXPECT_EQ(measure("graphics2d.beginScreen() for index = 1, 100 do graphics2d.drawBox(rects[index], styles[index % 3 + 1]) end"), empty);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics2d
