#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

class GeometryTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') square = {{0, 0}, {10, 0}, {10, 10}, {0, 10}} other = {{5, 5}, {15, 5}, {15, 15}, {5, 15}}");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(GeometryTest, CombinesAndOffsetsPolygons) {
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.unite(square, other))"), "175.0");
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.subtract(square, other)) .. ' ' .. m.polygon.area(m.polygon.intersect(square, other)) .. ' ' .. m.polygon.area(m.polygon.exclude(square, other))"), "75.0 25.0 150.0");
    EXPECT_EQ(lua("return #m.polygon.unite({square, {{20, 0}, {30, 0}, {30, 10}}})"), "2");
    EXPECT_EQ(lua("local grown = m.polygon.offset(square, 1, {join = 'miter'}) return m.polygon.area(grown)"), "144.0");
    EXPECT_EQ(lua("return #m.polygon.offset(square, -6)"), "0");
    EXPECT_EQ(lua("local ring = m.polygon.subtract(square, {{3, 3}, {7, 3}, {7, 7}, {3, 7}}) return #ring .. ' ' .. m.polygon.area(ring)"), "2 84.0");
    EXPECT_EQ(lua("return m.polygon.area({m.vec2(0, 0), m.vec2(10, 0), m.vec2(10, 10), m.vec2(0, 10)}) .. ' ' .. m.polygon.area({})"), "100.0 0.0");
    EXPECT_NE(lua("return m.polygon.offset(square, 1, {join = 'sharp'})").find("unknown value 'sharp'"), std::string::npos);
    EXPECT_NE(lua("return m.polygon.offset(square, 1, {limit = 3})").find("Unknown option \"limit\""), std::string::npos);
}

TEST_F(GeometryTest, StrokesLines) {
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.stroke({{0, 0}, {10, 0}}, 2))"), "20.0");
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.stroke({{0, 0}, {10, 0}}, 2, {cap = 'square'}))"), "24.0");
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.stroke(square, 2, {closed = true}))"), "80.0");
    EXPECT_NE(lua("return m.polygon.stroke(square, 0)").find("The width and the miter limit of a stroke must be finite numbers above 0."), std::string::npos);
}

TEST_F(GeometryTest, ResolvesOutlinesByARule) {
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.resolve({square, {{2, 2}, {8, 2}, {8, 8}, {2, 8}}}, 'evenOdd'))"), "64.0");
    EXPECT_EQ(lua("return m.polygon.area(m.polygon.resolve({square, {{2, 2}, {8, 2}, {8, 8}, {2, 8}}}))"), "100.0");
}

TEST_F(GeometryTest, SimplifiesAndDecomposesPolygons) {
    EXPECT_EQ(lua("return #m.polygon.simplify({{0, 0}, {5, 0.1}, {10, 0}, {10, 10}}, 0.5, false)"), "3");
    EXPECT_EQ(lua("return #m.polygon.simplify({{0, 0}, {5, 0.1}, {10, 0}, {10, 10}, {0, 10}}, 0.5)"), "4");
    // clang-format off
    fixture.runLua(R"(
        dent = {{0, 0}, {40, 0}, {20, 10}, {40, 40}, {0, 40}}
        pieces = m.polygon.decompose(dent)
        total = 0
        convex = true
        for _, piece in ipairs(pieces) do
            total = total + m.polygonSignedArea(piece)
            convex = convex and m.polygonConvex(piece)
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return #pieces .. ' ' .. total .. ' ' .. tostring(convex)"), "2 1200.0 true");
    EXPECT_EQ(lua("return #m.polygon.decompose(dent, 3)"), "3");
}

TEST_F(GeometryTest, TracesFieldsAndBitmaps) {
    // clang-format off
    fixture.runLua(R"(
        field = {}
        for y = 0, 4 do
            for x = 0, 4 do
                field[#field + 1] = (x >= 1 and x <= 3 and y >= 1 and y <= 3) and 1 or 0
            end
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("local outlines = m.marchingSquares.trace(field, 5, 5, {threshold = 0.5, spacing = 2, origin = {100, 0}}) return #outlines .. ' ' .. m.polygonSignedArea(outlines[1])"), "1 34.0");
    EXPECT_EQ(lua("local outlines = m.marchingSquares.traceBitmap({1, 0, 1, true, false, 0}, 3, 2) return #outlines"), "2");
    EXPECT_EQ(lua("local outline = m.marchingSquares.traceBitmap({1}, 1, 1, {spacing = 2, origin = {10, 20}})[1] return tostring(m.rect2dBounds(outline)) .. ' ' .. m.polygonSignedArea(outline)"), "Rect2D(10.0, 20.0, 2.0, 2.0) 2.0");
    EXPECT_NE(lua("return m.marchingSquares.traceBitmap({1}, 1, 1, {threshold = 0.5})").find("Unknown option \"threshold\""), std::string::npos);
    EXPECT_NE(lua("return m.marchingSquares.trace(field, 4, 5)").find("width times height"), std::string::npos);
    EXPECT_NE(lua("return m.marchingSquares.trace(field, 5, 5, {level = 1})").find("Unknown option \"level\""), std::string::npos);
}

TEST_F(GeometryTest, SamplesSplines) {
    fixture.runLua("curve = m.spline2d({{0, 0}, {100, 0}, {100, 100}}) loop = m.spline2d({{0, 0}, {10, 0}, {10, 10}}, {kind = 'bSpline', closed = true})");
    EXPECT_EQ(lua("return curve.kind .. ' ' .. tostring(curve.closed) .. ' ' .. curve.segmentCount .. ' ' .. #curve.points"), "catmullRom false 2 3");
    EXPECT_EQ(lua("return curve:point(0).x .. ' ' .. math.floor(curve:point(1).y + 0.5)"), "0.0 100");
    EXPECT_EQ(lua("return tostring(curve.length > 200) .. ' ' .. tostring(math.abs(curve:tangent(0):length() - 1) < 1e-4)"), "true true");
    EXPECT_EQ(lua("local points = curve:sampleByDistance(20) return tostring(#points >= 10) .. ' ' .. tostring(points[#points] == curve:point(1))"), "true true");
    EXPECT_EQ(lua("return #curve:sample(5) .. ' ' .. tostring(curve:pointAtDistance(0) == curve:point(0)) .. ' ' .. curve:parameterAtDistance(0)"), "5 true 0.0");
    EXPECT_EQ(lua("return tostring(math.abs(curve:tangentAtDistance(10).x - 1) < 0.1) .. ' ' .. loop.kind .. ' ' .. tostring(loop.closed)"), "true bSpline true");
    EXPECT_NE(lua("return m.spline2d({{0, 0}, {1, 0}}, {kind = 'bezier'})").find("3n + 1"), std::string::npos);
    EXPECT_NE(lua("return m.spline2d({{0, 0}, {1, 0}}, {kind = 'nurbs'})").find("unknown value 'nurbs'"), std::string::npos);
    EXPECT_EQ(lua("local points = curve:flatten(0.5) return tostring(#points > 8) .. ' ' .. tostring(points[1] == curve:point(0)) .. ' ' .. tostring(points[#points] == curve:point(1))"), "true true true");
    EXPECT_NE(lua("return curve:flatten(-1)").find("Flattening a spline needs a finite tolerance above 0."), std::string::npos);
    EXPECT_EQ(lua("return tostring(curve:tangent(1.5) == curve:tangent(1))"), "true");
    EXPECT_NE(lua("return m.spline2d({{5, 5}, {5, 5}}):tangent(0.5)").find("The spline stands still at this parameter, so it has no direction."), std::string::npos);
    EXPECT_NE(lua("return curve:sampleByDistance(0 / 0)").find("Sampling by distance needs a finite spacing above 0 that takes at most 16777216 steps along the curve."), std::string::npos);
    EXPECT_NE(lua("return curve:sampleByDistance(1e-30)").find("at most 16777216 steps along the curve"), std::string::npos);
}

TEST_F(GeometryTest, SpringsAndSmoothDamping) {
    fixture.runLua("spring = m.newSpring(0, 0.25) for i = 1, 120 do spring:update(10, 1 / 60) end");
    EXPECT_EQ(lua("return tostring(math.abs(spring.value - 10) < 0.01) .. ' ' .. spring.smoothTime"), "true 0.25");
    EXPECT_EQ(lua("spring.value = 3 spring.velocity = 2 spring.smoothTime = 1 return spring.value .. ' ' .. spring.velocity .. ' ' .. spring.smoothTime"), "3.0 2.0 1.0");
    EXPECT_EQ(lua("local value, velocity = m.smoothDamp(0, 10, 0, 0.3, 1 / 60) return tostring(value > 0 and value < 10) .. ' ' .. tostring(velocity > 0)"), "true true");
    EXPECT_EQ(lua("local value, velocity = m.smoothDamp(m.vec2(0, 0), {10, 0}, m.vec2(), 0.3, 1 / 60) return tostring(value.x > 0) .. ' ' .. tostring(velocity.x > 0) .. ' ' .. value.y"), "true true 0.0");
}

TEST_F(GeometryTest, DealsFromBagsAndWeightedChoices) {
    // clang-format off
    fixture.runLua(R"(
        bag = m.newShuffleBag({'sword', 'shield', 'potion'}, {counts = {1, 1, 2}, seed = 4})
        seen = {}
        for i = 1, 4 do
            local item = bag:next()
            seen[item] = (seen[item] or 0) + 1
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return seen.sword .. seen.shield .. seen.potion .. ' ' .. bag.remaining .. ' ' .. bag.size"), "112 0 4");
    EXPECT_EQ(lua("bag:refill() local rng = m.random(1) bag:next(rng) return bag.remaining"), "3");
    EXPECT_EQ(lua("local same = m.newShuffleBag({'a', 'b', 'c'}, {seed = 9}) local again = m.newShuffleBag({'a', 'b', 'c'}, {seed = 9}) return same:next() == again:next()"), "true");
    EXPECT_NE(lua("return m.newShuffleBag({'a', 'b'}, {counts = {1}})").find("one count per item"), std::string::npos);
    EXPECT_NE(lua("return m.newShuffleBag({'a'}, {counts = {0}})").find("at least one item"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        loot = m.newWeightedChoice({'common', 'rare', 'never'}, {9, 1, 0}, {seed = 3})
        counts = {common = 0, rare = 0, never = 0}
        for i = 1, 2000 do
            local item = loot:pick()
            counts[item] = counts[item] + 1
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(counts.common > counts.rare * 5) .. ' ' .. counts.never .. ' ' .. loot.size .. ' ' .. string.format('%.3f', loot:probability(2))"), "true 0 3 0.100");
    EXPECT_EQ(lua("return loot:pick(m.random(5)) ~= nil"), "true");
    EXPECT_EQ(lua("return m.newWeightedChoice({'never', 'always'}, {0, 1}):pick()"), "always");
    EXPECT_EQ(lua("local items, weights = {'a', 'b', 'c', 'd'}, {1, 1, 1, 1} local one, other = m.newWeightedChoice(items, weights, {seed = 9}), m.newWeightedChoice(items, weights, {seed = 9}) for draw = 1, 50 do if one:pick() ~= other:pick() then return 'differs' end end return 'same'"), "same");
    EXPECT_NE(lua("return m.newWeightedChoice({'a'}, {1}, {seeds = 1})").find("Unknown option \"seeds\"."), std::string::npos);
    EXPECT_NE(lua("return m.newWeightedChoice({'a'}, {1, 2})").find("one weight per item"), std::string::npos);
    EXPECT_NE(lua("return m.newWeightedChoice({'a'}, {-1})").find("not negative"), std::string::npos);
}

TEST_F(GeometryTest, CellularWarpAndVaryingPoisson) {
    fixture.runLua("noise = m.noise2d(3) nearest, second, cell = noise:cellular(1.5, 2.5) wx, wy = noise:warp(10, 20, 4, 0.1)");
    EXPECT_EQ(lua("return tostring(nearest <= second) .. ' ' .. tostring(cell >= 0 and cell < 1) .. ' ' .. tostring(math.abs(wx - 10) <= 4 and math.abs(wy - 20) <= 4)"), "true true true");
    EXPECT_EQ(lua("return tostring(math.abs(wx - 10) > 0.01 and math.abs(wy - 20) > 0.01)"), "true");

    // clang-format off
    fixture.runLua(R"(
        points = m.poissonDisk2d({area = {0, 0, 200, 100}, minimumDistance = 5, maximumDistance = 20, seed = 2, distance = function(point) return point.x < 100 and 5 or 20 end})
        left = 0
        for _, point in ipairs(points) do
            if point.x < 100 then left = left + 1 end
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(left > (#points - left) * 4)"), "true");
    EXPECT_NE(lua("return m.poissonDisk2d({area = {0, 0, 10, 10}, minimumDistance = 5, distance = 30})").find("The option \"distance\" must be a function, not number."), std::string::npos);
    EXPECT_NE(lua("return m.poissonDisk2d({area = {0, 0, 10, 10}, minimumDistance = 5, maximumDistance = 1, distance = function() return 5 end})").find("maximum distance"), std::string::npos);
}

} // namespace haylen::lua::math
