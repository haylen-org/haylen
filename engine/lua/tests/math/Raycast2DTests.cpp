#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

TEST(Raycast2DLuaTest, CastsRaysFromLua) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math')");

    EXPECT_EQ(fixture.lua("local hit = m.raycastSegment({0, 0}, {100, 0}, {{50, -10}, {50, 10}}) return hit.point.x .. ' ' .. hit.normal.x .. ' ' .. hit.distance .. ' ' .. hit.fraction"), "50.0 -1.0 50.0 0.5");
    EXPECT_EQ(fixture.lua("return tostring(m.raycastSegment({0, 0}, {10, 0}, {start = {50, -10}, ['end'] = {50, 10}}))"), "nil");
    EXPECT_EQ(fixture.lua("return m.raycastRect({0, 0}, {100, 0}, m.rect2d(40, -5, 10, 10)).point.x"), "40.0");
    EXPECT_EQ(fixture.lua("return m.raycastCircle({0, 0}, {100, 0}, {center = {60, 0}, radius = 10}).distance"), "50.0");
    EXPECT_EQ(fixture.lua("return m.raycastPolygon({0, 0}, {100, 0}, {{50, -10}, {60, 0}, {50, 10}, {40, 0}}).index"), "3");
    EXPECT_EQ(fixture.lua("return m.raycastChain({30, 5}, {30, -20}, {{20, 0}, {20, 10}, {40, 10}, {40, 0}}, true).index .. ' ' .. tostring(m.raycastChain({30, 5}, {30, -20}, {{20, 0}, {20, 10}, {40, 10}, {40, 0}}))"), "4 nil");

    fixture.runLua("walls = {{{60, 0}, {60, 10}}, {{30, 0}, {30, 10}}, {{90, 0}, {90, 10}}}");
    EXPECT_EQ(fixture.lua("return m.raycastSegments({0, 5}, {100, 5}, walls).index"), "2");
    EXPECT_EQ(fixture.lua("local hits = m.raycastSegmentsAll({0, 5}, {100, 5}, walls) return #hits .. ' ' .. hits[1].index .. hits[2].index .. hits[3].index"), "3 213");
    EXPECT_EQ(fixture.lua("return #m.raycastSegmentsAll({0, 5}, {100, 5}, walls, 1)"), "1");

    fixture.runLua("mirrors = {{{100, -50}, {100, 50}}, {{0, -50}, {0, 50}}}");
    EXPECT_EQ(fixture.lua("local hits, finish = m.bounceRay({50, 0}, {1, 0}, 1000, 2, mirrors) return #hits .. ' ' .. math.floor(hits[2].distance + 0.5) .. ' ' .. math.floor(finish.x + 0.5)"), "3 150 100");
    EXPECT_EQ(fixture.lua("local fan = m.rayFan({50, 0}, 0, m.pi, 3, 200, mirrors) return tostring(fan[1]) .. ' ' .. fan[2].index .. ' ' .. tostring(fan[3])"), "false 1 false");
    EXPECT_NE(fixture.lua("m.bounceRay({0, 0}, {0, 0}, 10, 1, mirrors)").find("the direction must not be zero"), std::string::npos);
    EXPECT_NE(fixture.lua("m.bounceRay({0, 0}, {1, 0}, 10, -1, mirrors)").find("must not be negative"), std::string::npos);
}

// A ray keeps a unit direction, so the distances along it are lengths in world units, and a ray without a length has no end.
TEST(Raycast2DLuaTest, MakesRaysWithAUnitDirection) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math')");

    EXPECT_EQ(fixture.lua("local ray = m.ray2d({10, 0}, {0, 4}, 20) return tostring(ray.origin) .. ' ' .. tostring(ray.direction) .. ' ' .. ray.length .. ' ' .. tostring(ray:at(5)) .. ' ' .. tostring(ray:endPoint()) .. ' ' .. ray:fractionAt(5)"), "Vec2(10.0, 0.0) Vec2(0.0, 1.0) 20.0 Vec2(10.0, 5.0) Vec2(10.0, 20.0) 0.25");
    EXPECT_EQ(fixture.lua("local ray = m.ray2dBetween({2, 2}, {2, 10}) local open = m.ray2d({0, 0}, {-3, 0}) return tostring(ray.direction) .. ' ' .. ray.length .. ' ' .. tostring(open.direction) .. ' ' .. tostring(open.length == math.huge) .. ' ' .. open:fractionAt(5)"), "Vec2(0.0, 1.0) 8.0 Vec2(-1.0, 0.0) true 0.0");
    EXPECT_NE(fixture.lua("local ray = m.ray2d({0, 0}, {1, 0}) ray.direction = {2, 0}").find("The direction of a ray must have a length of one. Make the ray with \"ray2d\" of \"haylen.math\", which scales its direction."), std::string::npos);
    EXPECT_NE(fixture.lua("return m.ray2d({0, 0}, {0, 0})").find("The vector has no direction, because its length is zero."), std::string::npos);
}

} // namespace haylen::lua::math
