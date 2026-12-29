#include "runtime/Collector.hpp"

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <map>
#include <string>
#include <utility>

#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

class CollectorTest : public ::testing::Test {
  protected:
    // An app whose scripts lost a table that lived through many frames, with a function that tells whether it left.
    [[nodiscard]] static std::map<std::string, std::string> makeApp(const std::string& section) {
        // clang-format off
        return {{"haylen.json", R"({"name": "Collector", "identifier": "com.haylen.app.tests", "lua": )" + section + "}"}, {"source/main.lua", R"(
            kept = setmetatable({}, {__mode = 'k'})
            value = {}
            kept[value] = true
            function left() return tostring(next(kept) == nil) end
        )"}};
        // clang-format on
    }
};

TEST_F(CollectorTest, GivesAStepTheTimeThatTheFrameHasLeftWithinItsBounds) {
    struct Case {
        double left = 0.0;
        double pressure = 0.0;
        double milliseconds = 0.0;
    };

    constexpr std::array<Case, 6> kCases{{{-3.0, 0.0, 0.5}, {4.0, 0.0, 1.0}, {14.0, 0.0, 2.0}, {-3.0, 1.0, 4.0}, {14.0, 0.5, 3.0}, {14.0, 9.0, 4.0}}};
    for (const Case& entry : kCases) {
        const Collector::Duration bound = Collector::getBound(std::chrono::duration<double, std::milli>(entry.left), entry.pressure);
        EXPECT_NEAR((std::chrono::duration<double, std::milli>(bound).count()), entry.milliseconds, 0.001) << entry.left << " ms left at the pressure " << entry.pressure;
    }
}

TEST_F(CollectorTest, LeavesTheCollectorToAnAppThatTakesItOver) {
    for (const auto& [section, left] : {std::pair{"{}", "true"}, std::pair{R"({"collector": "app"})", "false"}}) {
        test::LuaFixture fixture(makeApp(section));
        fixture.runLua("value = nil");
        fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory});
        EXPECT_EQ(fixture.lua("return left()"), left) << section;
        EXPECT_EQ(fixture.lua("collectgarbage() return left()"), "true") << section;
    }
}

TEST_F(CollectorTest, KeepsTheCollectorOfAScriptStopped) {
    test::LuaFixture fixture(makeApp("{}"));
    fixture.runLua("collectgarbage('stop') value = nil");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory});
    EXPECT_EQ(fixture.lua("return left()"), "false");
}

// The collector works by the time that a frame has left, so two machines free the same value at two moments. A replay and a server still reach the state of the player, since a body, a shape or a joint that a script drops stays in its world until the world or the script removes it.
TEST_F(CollectorTest, ReachesTheSameSimulationWhateverTheMomentOfTheCollections) {
    test::LuaFixture fixture(makeApp("{}"));
    // clang-format off
    fixture.runLua(R"(
        local nodes, physics2d = require('haylen.nodes'), require('haylen.physics2d')
        function simulate(collect)
            collectgarbage('restart')
            local world = physics2d.world(nodes.newWorld())
            world:addBody({type = 'static', shape = physics2d.newBox({4000, 40}), position = {0, 320}})
            local first = world:addBody({shape = physics2d.newCircle(12), position = {0, 0}, restitution = 0.6})
            for step = 1, 240 do
                if step % 4 == 0 then
                    local crate = world:addBody({shape = physics2d.newBox({20, 20}), position = {step % 60 - 30, -step}, restitution = 0.4})
                    if step % 12 == 0 then world:addJoint('distance', first, crate, {point = first.position, secondPoint = crate.position, spring = {frequency = 2, damping = 0.3}}) end
                end
                local scratch = {}
                for index = 1, 50 do scratch[index] = {step, index, tostring(index)} end
                collect(step)
                world:step(1 / 60)
            end
            collectgarbage('restart')
            return world.bodyCount .. ' ' .. tostring(world:stateHash())
        end
    )");
    // clang-format on
    const std::string never = fixture.lua("collectgarbage('stop') return simulate(function() collectgarbage('stop') end)");
    ASSERT_TRUE(never.starts_with("62 ")) << never;
    EXPECT_EQ(fixture.lua("return simulate(function() collectgarbage() end)"), never);
    EXPECT_EQ(fixture.lua("return simulate(function(step) if step % 7 == 0 then collectgarbage('step') end end)"), never);
}

} // namespace haylen::lua
