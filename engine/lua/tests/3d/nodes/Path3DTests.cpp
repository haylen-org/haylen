#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::nodes3d {

// A script reads and gives the curve of a path, asks for its places, and hears the end of the way from the handle of the follower and from the events of a component type alike.
TEST(PathBinding3DTest, RidesAPathAndHearsItsEnd) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        nodes = require('haylen.nodes')
        nodes3d = require('haylen.nodes3d')
        heard = {}
        nodes.addComponentType({
            name = 'rider',
            events = {pathFollower3d = {complete = function(self, event) heard[#heard + 1] = 'rider ' .. event.distance end}},
        })
        tree = nodes3d.tree(nodes.newWorld())
        track = tree:add({name = 'Track', position = {0, 1, 0}, components = {path3d = {kind = 'linear', points = {{0, 0, 0}, m.vec3(10, 0, 0)}}}})
        path = nodes3d.path(track:component('path3d'))
        car = tree:add({name = 'Car', components = {pathFollower3d = {path = 'Track', speed = 6, loop = 'once'}, rider = {}}})
        follower = nodes3d.pathFollower(car:component('pathFollower3d'))
        connection = follower:on('complete', function(event) heard[#heard + 1] = string.format('car %g %d', event.distance, event.passes) end, {owner = car})
        lap = tree:add({name = 'Lap', components = {pathFollower3d = {path = 'Track', speed = -1, distance = 0.05}}})
        nodes3d.pathFollower(lap:component('pathFollower3d')):on('loop', function(event) heard[#heard + 1] = 'lap ' .. event.passes end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local place = path:place(4) local ahead = place.rotation:rotate(m.forward()) return string.format('%g %g %g %.1f %.1f', path.length, place.position.x, place.position.y, ahead.x, path:closestDistance(m.vec3(3, 9, 0)))"), "10 4 1 1.0 3.0");
    fixture.frames(20, 0.1);
    EXPECT_EQ(fixture.lua("table.sort(heard) return table.concat(heard, ', ')"), "car 10 0, lap 1, rider 10.0");
    EXPECT_EQ(fixture.lua("return string.format('%g %g %s', car.position.x, follower.path.length, follower.component == car:component('pathFollower3d'))"), "10 10 true");

    // A curve that the script made takes the place of the points.
    EXPECT_EQ(fixture.lua("path.spline = m.spline3d({{0, 0, 0}, {0, 0, -4}}, {kind = 'linear'}) return string.format('%g %g %d', path.length, path.spline:point(1).z, #track:component('path3d'):get('points'))"), "4 -4 2");
    EXPECT_NE(fixture.lua("follower:on('stop', function() end)").find("A path follower has no event \"stop\". Listen to \"complete\" or \"loop\"."), std::string::npos);
    EXPECT_NE(fixture.lua("nodes3d.path(tree:add({components = {path3d = {}}}):component('path3d')):place(1)").find("has no points"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::nodes3d
