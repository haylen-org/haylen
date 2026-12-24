#include <gtest/gtest.h>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation2d {

TEST(Chain2DTest, BendsLegsAndBodiesFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation2d = require('haylen.animation2d')
        local collections = require('haylen.collections')
        local leg = animation2d.newChain({x = 0, y = 0, lengths = {50, 50}})
        local reached = leg:reach(60, 0, {pole = {30, -100}})
        local kneeX, kneeY = leg:point(2)
        local body = animation2d.newChain({segments = 4, length = 10, angle = math.pi, maxBend = 9})
        body:follow(5, 0)
        local buffer = collections.newFloatBuffer(12)
        body:writePoints(buffer, 3)
        body:setPoint(5, 0, 50)
        body:follow(5, 0)
        body.x = 105
        local endX = body:point(body.count)
        return string.format('%s %s %d %d %.0f %.0f %.0f %.2f %.0f %.0f', tostring(reached), tostring(kneeY < -20), leg.count, body.count, body.length, buffer[3], buffer[5], body.maxBend, endX, math.deg(leg:angle(2)) - math.deg(leg:angle(1)) > 0 and 1 or -1)
    )"), "true true 3 5 40 5 -5 3.14 79 1");
    // clang-format on
    EXPECT_EQ(fixture.lua("local leg = require('haylen.animation2d').newChain({x = 10, y = 0, lengths = {50, 50}}) leg:reach(40, 40) leg:straighten(math.pi / 2) local x, y = leg:point(3) return string.format('%.0f %.0f %.0f', x, y, math.abs(leg:angle(2) - leg:angle(1)))"), "10 100 0");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local ok, message = pcall(animation2d.newChain, {lengths = {10}, segments = 2, length = 5}) return message:match('A chain.*')"), "A chain takes the lengths of its segments either as \"lengths\" or as \"segments\" of the same \"length\".");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local ok, message = pcall(animation2d.newChain, {x = 1}) return message:match('A chain.*')"), "A chain takes the lengths of its segments either as \"lengths\" or as \"segments\" of the same \"length\".");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local ok, message = pcall(animation2d.newChain, {segments = 0, length = 5}) return message:match('A chain.*')"), "A chain needs from 1 to 4096 segments in \"segments\".");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local ok, message = pcall(animation2d.newChain, {segments = 2, length = -1}) return message:match('Every.*')"), "Every segment of a chain needs a finite length greater than zero.");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local ok, message = pcall(animation2d.newChain, {lengths = {1}, width = 2}) return message:match('Unknown.*')"), "Unknown option \"width\".");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local chain = animation2d.newChain({lengths = {1}}) local ok, message = pcall(chain.reach, chain, 1, 1, {steps = 2}) return message:match('Unknown.*')"), "Unknown option \"steps\".");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local chain = animation2d.newChain({lengths = {1, 1}}) local ok, message = pcall(chain.reach, chain, 1, 1, {iterations = 1001}) return message:match('a reach.*')"), "a reach needs from 1 to 1000 iterations)");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local chain = animation2d.newChain({lengths = {1}}) local ok, message = pcall(chain.point, chain, 3) return message:match('points are.*')"), "points are numbered from one to the count of the chain)");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local chain = animation2d.newChain({lengths = {1}}) local ok, message = pcall(chain.setPoint, chain, 0, 1, 1) return message:match('points are.*')"), "points are numbered from one to the count of the chain)");
    EXPECT_EQ(fixture.lua("local animation2d = require('haylen.animation2d') local collections = require('haylen.collections') local chain = animation2d.newChain({lengths = {1, 1}}) local ok, message = pcall(chain.writePoints, chain, collections.newFloatBuffer(6), 2) return message:match('The buffer.*')"), "The buffer holds 6 values, and the 3 points of the chain need 6 from value 2 on.");
}

} // namespace haylen::lua::animation2d
