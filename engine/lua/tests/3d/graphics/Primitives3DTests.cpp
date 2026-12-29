#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes mesh data from the generators of `graphics3d.primitives` on the headless engine, from their options, outlines, curves and functions.
class Primitives3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d') primitives = graphics3d.primitives");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Primitives3DTest, MakesSolidsFromTheirOptions) {
    EXPECT_EQ(lua("local box = primitives.box({size = m.vec3(2, 2, 2)}) return box.vertexCount .. ' ' .. box.indexCount"), "24 36");
    EXPECT_EQ(lua("return primitives.icosphere({subdivisions = 1}).indexCount"), "240");
    EXPECT_EQ(lua("return primitives.tetrahedron().indexCount .. ' ' .. primitives.octahedron({radius = 2}).indexCount"), "12 24");
    EXPECT_EQ(lua("return tostring(primitives.torusKnot():has('tangent')) .. ' ' .. tostring(primitives.plane({tangents = false}):has('tangent'))"), "true false");
    EXPECT_EQ(lua("local room = primitives.sphere({widthSegments = 8, heightSegments = 4, arc = math.pi, inward = true}) return room.vertexCount .. ' ' .. room.indexCount"), "45 144");
}

TEST_F(Primitives3DTest, MakesMeshesFromOutlinesCurvesAndFunctions) {
    // clang-format off
    fixture.runLua(R"(
        square = {m.vec2(0, 0), m.vec2(1, 0), m.vec2(1, 1), m.vec2(0, 1)}
        extruded = primitives.extrude({square}, {depth = 0.5})
        vase = primitives.lathe({m.vec2(0.5, 0), m.vec2(0.6, 0.5), m.vec2(0.5, 1)}, {segments = 8})
        tube = primitives.tube(m.spline3d({m.vec3(0, 0, 0), m.vec3(0, 0, -2), m.vec3(1, 0, -4)}), {radius = 0.1})
        sheet = primitives.parametric(function(uv, position)
            for point = 1, #uv // 2 do
                position:set(point * 3 - 2, uv[point * 2 - 1], uv[point * 2], 0)
            end
        end, {columns = 4, rows = 4})
    )");
    // clang-format on

    EXPECT_EQ(lua("return tostring(extruded.vertexCount > 0) .. ' ' .. tostring(vase.vertexCount > 0) .. ' ' .. tostring(tube.vertexCount > 0)"), "true true true");
    EXPECT_EQ(lua("return sheet.box.max.x .. ' ' .. sheet.box.max.y"), "1.0 1.0");
}

TEST_F(Primitives3DTest, RaisesTextAndVectorImages) {
    // clang-format off
    fixture.runLua(R"(
        local graphics = require('haylen.graphics')
        local font = require('haylen.text').fontFamily('default')
        sign = primitives.text(font, 'Hi', {size = 2, depth = 0.5, style = {size = 64}})
        letters = font:outlines('Hi', {size = 64})
        logo, colors = primitives.vectorImage(graphics.newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="50" fill="#FF0000"/><rect y="50" width="100" height="50" fill="#0000FF"/></svg>'), {scale = 0.02, depth = 0.1})
    )");
    // clang-format on

    EXPECT_EQ(lua("return #letters .. ' ' .. sign.box.max.z .. ' ' .. tostring(sign.box.max.y - sign.box.min.y > 1 and sign.box.max.y - sign.box.min.y < 2)"), "3 0.5 true");
    EXPECT_EQ(lua("return #colors .. ' ' .. colors[1].r .. ' ' .. #logo.submeshes .. ' ' .. string.format('%.2f', logo.box.max.x)"), "2 1.0 2 1.00");
    EXPECT_EQ(lua("return #primitives.lineBox({widthSegments = 2})"), "32");
}

TEST_F(Primitives3DTest, AnswersWithClearSentencesForWrongOptions) {
    EXPECT_NE(lua("primitives.capsule({radius = 1, height = 1})").find("The height of a capsule must be at least twice its radius"), std::string::npos);
    EXPECT_NE(lua("primitives.box({width = 2})").find("Unknown option \"width\"."), std::string::npos);
    EXPECT_NE(lua("primitives.polyhedron({m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, 0, 1)}, {{1, 2, 9}})").find("Face 1 of a polyhedron names corner 9, past the last of its 4 corners."), std::string::npos);
    EXPECT_NE(lua("primitives.polyhedron({m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, 0, 1)}, {{0, 1, 2}})").find("The faces of a polyhedron name its vertices counting from 1."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
