#include <gtest/gtest.h>

#include <map>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

class SimulationDeterminismTest : public ::testing::Test {
  protected:
    // An app whose `lua.hashSeed` is the seed and whose module `simulation` steps a flock that draws random numbers while `pairs` visits it by name, steers with the math of the engine and returns the FNV-1a hash of its state.
    [[nodiscard]] static std::map<std::string, std::string> makeApp(const std::string& hashSeed) {
        // clang-format off
        return {
            {"haylen.json", R"({"name": "Simulation", "identifier": "com.haylen.app.tests", "lua": {"hashSeed": )" + hashSeed + "}}"},
            {"source/main.lua", ""},
            {"source/simulation.lua", R"(
                local m = require('haylen.math')

                local Simulation = {names = {'ash', 'birch', 'cedar', 'elm', 'fir', 'hazel', 'juniper', 'larch', 'maple', 'oak', 'pine', 'rowan'}}

                function Simulation.newFlock(random)
                    local flock = {}
                    for index, name in ipairs(Simulation.names) do
                        flock[name] = {x = random:range(-8.0, 8.0), y = random:range(-8.0, 8.0), heading = index * 0.5, energy = random:integer(50, 100), target = name}
                    end

                    return flock
                end

                function Simulation.step(flock, random, tick)
                    for name, bird in pairs(flock) do
                        if random:nextFloat() < 0.05 then
                            bird.target = Simulation.names[random:integer(1, #Simulation.names)]
                        end

                        local target = flock[bird.target]
                        local bearing = m.atan2(target.y - bird.y, target.x - bird.x)
                        bird.heading = bird.heading + m.sin(bearing - bird.heading) * 0.1 + random:range(-0.02, 0.02)

                        local speed = 3.0 * m.exp(-0.01 * (tick % 90)) / (1.0 + #name / 3)
                        bird.x = bird.x + m.cos(bird.heading) * speed / 60
                        bird.y = bird.y + m.sin(bird.heading) * speed / 60
                        bird.energy = bird.energy - bird.energy // 40 + (tick ~ #name) % 3
                    end
                end

                function Simulation.hash(flock)
                    local hash = 0xCBF29CE484222325
                    for _, name in ipairs(Simulation.names) do
                        local bird = flock[name]
                        local bytes = string.pack('<dddi8s1', bird.x, bird.y, bird.heading, bird.energy, bird.target)
                        for index = 1, #bytes do
                            hash = (hash ~ bytes:byte(index)) * 0x100000001B3
                        end
                    end

                    return string.format('%016x', hash)
                end

                function Simulation.run(steps)
                    local random = m.random(573)
                    local flock = Simulation.newFlock(random)
                    for tick = 1, steps do
                        Simulation.step(flock, random, tick)
                    end

                    return Simulation.hash(flock)
                end

                return Simulation
            )"},
        };
        // clang-format on
    }

    [[nodiscard]] static std::string run(const std::string& hashSeed) {
        test::LuaFixture fixture(makeApp(hashSeed));
        return fixture.lua("return require('simulation').run(1200)");
    }
};

TEST_F(SimulationDeterminismTest, ReachesTheSameStateToTheBitOnEveryPlatform) {
    EXPECT_EQ(run("1234"), "d6983397c23698d9");
}

TEST_F(SimulationDeterminismTest, FollowsTheOrderThatTheSeedOfTheHashesGivesTheNames) {
    EXPECT_NE(run("7"), run("1234"));
}

} // namespace haylen::lua::core
