#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

TEST(Raycast2DTest, CastsRaysFromLua) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math')");

    EXPECT_EQ(fixture.lua("local hit = m.ray2dBetween({0, 0}, {100, 0}):cast(m.segment2d({50, -10}, {50, 10})) return hit.point.x .. ' ' .. hit.normal.x .. ' ' .. hit.distance .. ' ' .. hit.fraction"), "50.0 -1.0 50.0 0.5");
    EXPECT_EQ(fixture.lua("return tostring(m.ray2dBetween({0, 0}, {10, 0}):castSegments({{start = {50, -10}, ['end'] = {50, 10}}}))"), "nil");
    EXPECT_EQ(fixture.lua("return m.ray2dBetween({0, 0}, {100, 0}):cast(m.rect2d(40, -5, 10, 10)).point.x"), "40.0");
    EXPECT_EQ(fixture.lua("return m.ray2dBetween({0, 0}, {100, 0}):cast(m.circle2d({60, 0}, 10)).distance"), "50.0");
    EXPECT_EQ(fixture.lua("return m.ray2dBetween({0, 0}, {100, 0}):castPolygon({{50, -10}, {60, 0}, {50, 10}, {40, 0}}).index"), "3");
    EXPECT_EQ(fixture.lua("return m.ray2dBetween({30, 5}, {30, -20}):castChain({{20, 0}, {20, 10}, {40, 10}, {40, 0}}, {closed = true}).index .. ' ' .. tostring(m.ray2dBetween({30, 5}, {30, -20}):castChain({{20, 0}, {20, 10}, {40, 10}, {40, 0}}))"), "4 nil");

    fixture.runLua("walls = {{{60, 0}, {60, 10}}, {{30, 0}, {30, 10}}, {{90, 0}, {90, 10}}}");
    EXPECT_EQ(fixture.lua("return m.ray2dBetween({0, 5}, {100, 5}):castSegments(walls).index"), "2");
    EXPECT_EQ(fixture.lua("local hits = m.ray2dBetween({0, 5}, {100, 5}):castSegmentsAll(walls) return #hits .. ' ' .. hits[1].index .. hits[2].index .. hits[3].index"), "3 213");
    EXPECT_EQ(fixture.lua("return #m.ray2dBetween({0, 5}, {100, 5}):castSegmentsAll(walls, {limit = 1})"), "1");

    fixture.runLua("mirrors = {{{100, -50}, {100, 50}}, {{0, -50}, {0, 50}}}");
    EXPECT_EQ(fixture.lua("local hits, finish = m.ray2d({50, 0}, {1, 0}, 1000):bounce(mirrors, 2) return #hits .. ' ' .. math.floor(hits[2].distance + 0.5) .. ' ' .. math.floor(finish.x + 0.5)"), "3 150 100");
    EXPECT_EQ(fixture.lua("local fan = m.ray2d({50, 0}, {1, 0}, 200):castFan(mirrors, m.pi, 3) return tostring(fan[1]) .. ' ' .. fan[2].index .. ' ' .. tostring(fan[3])"), "false 1 false");
    EXPECT_NE(fixture.lua("m.ray2dBetween({0, 0}, {1, 0}):cast({1, 2, 3, 4})").find("A ray casts against a Rect2D, a Circle2D or a Segment2D, not a table."), std::string::npos);
    EXPECT_NE(fixture.lua("m.ray2dBetween({0, 0}, {1, 0}):castChain({{1, 0}, {2, 0}}, {loop = true})").find("Unknown option \"loop\"."), std::string::npos);
    EXPECT_NE(fixture.lua("m.ray2d({0, 0}, {1, 0}, 10):bounce(mirrors, -1)").find("must not be negative"), std::string::npos);
}

// A ray keeps a unit direction, so the distances along it are lengths in world units, and a ray without a length has no end.
TEST(Raycast2DTest, MakesRaysWithAUnitDirection) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math')");

    EXPECT_EQ(fixture.lua("local ray = m.ray2d({10, 0}, {0, 4}, 20) return tostring(ray.origin) .. ' ' .. tostring(ray.direction) .. ' ' .. ray.length .. ' ' .. tostring(ray:at(5)) .. ' ' .. tostring(ray:endPoint()) .. ' ' .. ray:fractionAt(5)"), "Vec2(10.0, 0.0) Vec2(0.0, 1.0) 20.0 Vec2(10.0, 5.0) Vec2(10.0, 20.0) 0.25");
    EXPECT_EQ(fixture.lua("local ray = m.ray2dBetween({2, 2}, {2, 10}) local open = m.ray2d({0, 0}, {-3, 0}) return tostring(ray.direction) .. ' ' .. ray.length .. ' ' .. tostring(open.direction) .. ' ' .. tostring(open.length == math.huge) .. ' ' .. open:fractionAt(5)"), "Vec2(0.0, 1.0) 8.0 Vec2(-1.0, 0.0) true 0.0");
    EXPECT_NE(fixture.lua("local ray = m.ray2d({0, 0}, {1, 0}) ray.direction = {2, 0}").find("The direction of a ray must have a length of one. Make the ray with \"ray2d\" of \"haylen.math\", which scales its direction."), std::string::npos);
    EXPECT_NE(fixture.lua("return m.ray2d({0, 0}, {0, 0})").find("The vector has no direction, because its length is zero."), std::string::npos);
}

} // namespace haylen::lua::math
