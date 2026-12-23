#include <gtest/gtest.h>

#include "support/LuaFixture.hpp"

namespace haylen::lua::nodes {

// The nodes that a scene moves in `fixedUpdate` with the option `interpolate`.
class InterpolationTest : public ::testing::Test {
  protected:
    // Each step moves the nodes by one unit and turns the 2D node by half a radian, and each frame keeps how far every drawn value lies from a motion at an even speed.
    // clang-format off
    static constexpr const char* kScene = R"(
        local world = require('haylen.nodes').newWorld()
        steps, time, lowest, highest = 0, 0, {}, {}
        flat = require('haylen.nodes2d').tree(world):add({interpolate = true})
        solid = require('haylen.nodes3d').tree(world):add({interpolate = true})
        tip = solid:add({position = require('haylen.math').vec3(0, 2, 0)})

        local function keep(name, value)
            lowest[name] = math.min(lowest[name] or value, value)
            highest[name] = math.max(highest[name] or value, value)
        end

        function spread()
            local widest = 0
            for name, value in pairs(highest) do widest = math.max(widest, value - lowest[name]) end
            return widest
        end

        require('haylen.scene').push({
            fixedUpdate = function()
                steps = steps + 1
                flat.x = flat.x + 1
                flat.rotation = (flat.rotation + 0.5) % (2 * math.pi)
                solid.x = solid.x + 1
                if jump then
                    solid.x = 500
                    solid:resetInterpolation()
                    jump = false
                end
            end,
            update = function(_, seconds) time = time + seconds end,
            lateUpdate = function()
                if steps < 2 then return end
                keep('flat', flat.worldPosition.x - time * 60)
                keep('angle', math.cos(flat.worldRotation - time * 30))
                keep('tip', tip.worldPosition.x - time * 60)
            end,
        })
    )";
    // clang-format on

    test::LuaFixture fixture;
};

TEST_F(InterpolationTest, MovesTheNodesOfTheStepsEvenlyAtAnyFrameRate) {
    fixture.runLua(kScene);
    for (const double rate : {144.0, 50.0, 240.0, 90.0, 60.0, 30.0}) {
        fixture.frames(12, 1.0 / rate);
    }

    EXPECT_EQ(fixture.lua("return tostring(steps > 20) .. ' ' .. (spread() < 0.01 and 'even' or spread())"), "true even");
    EXPECT_EQ(fixture.lua("return tostring(solid.x == steps) .. ' ' .. tostring(solid.interpolate)"), "true true");

    // A node that a step puts somewhere else shows there at once, and so does one that moves between the steps.
    fixture.runLua("jump = true");
    for (int frame = 0; frame < 8 && fixture.lua("return tostring(jump)") == "true"; ++frame) {
        fixture.frames(1, 1.0 / 240.0);
    }

    EXPECT_EQ(fixture.lua("return tip.worldPosition.x .. ' ' .. solid.x"), "500.0 500.0");
    EXPECT_EQ(fixture.lua("flat.x = -40 return flat.worldPosition.x"), "-40.0");
}

} // namespace haylen::lua::nodes
