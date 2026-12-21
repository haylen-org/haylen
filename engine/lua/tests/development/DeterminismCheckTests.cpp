#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Log.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::development {

// Runs a step of a simulation that reads the clock, the random generator of the Lua state and the order of keys that follow addresses, next to code outside the step that reads the same.
class DeterminismCheckTest : public ::testing::Test {
  protected:
    static constexpr const char* kMain = "local snapshots = require('haylen.snapshots')\n"
                                         "Simulation = {}\n"
                                         "function Simulation.step()\n"
                                         "    snapshots.setSimulating(true)\n"
                                         "    local now = os.time()\n"
                                         "    local roll = math.random()\n"
                                         "    local names = {}\n"
                                         "    for name in pairs({alpha = 1, beta = 2}) do names[#names + 1] = name end\n"
                                         "    local count = 0\n"
                                         "    for key in pairs({[{}] = 1, [print] = 2}) do count = count + 1 end\n"
                                         "    snapshots.setSimulating(false)\n"
                                         "    return now > 0 and roll >= 0 and #names == 2 and count == 2\n"
                                         "end\n"
                                         "function Simulation.view()\n"
                                         "    return os.clock() >= 0 and math.random() >= 0\n"
                                         "end\n";

    // The warnings of the check while the app runs a step twice and the code outside the step once.
    [[nodiscard]] static std::vector<std::string> runSteps(bool development) {
        test::LuaFixture fixture({{"source/main.lua", kMain}}, nullptr, test::LuaFixture::Options{.development = development});
        std::vector<std::string> warnings;
        // clang-format off
        test::LogListener listener([&warnings](haylen::core::Log::Level, std::string_view line) {
            if (line.find("The step of the simulation") != std::string_view::npos) {
                warnings.emplace_back(line);
            }
        });
        // clang-format on
        EXPECT_EQ(fixture.lua("return Simulation.step()"), "true");
        EXPECT_EQ(fixture.lua("return Simulation.step()"), "true");
        EXPECT_EQ(fixture.lua("return Simulation.view()"), "true");
        listener.stop();
        return warnings;
    }

    [[nodiscard]] static bool hasWarning(const std::vector<std::string>& warnings, std::string_view text) {
        return std::ranges::any_of(warnings, [text](const std::string& warning) { return warning.find(text) != std::string::npos; });
    }
};

TEST_F(DeterminismCheckTest, WarnsOnceForEachPlaceOfAStepThatReadsWhatDiffersBetweenMachines) {
    const std::vector<std::string> warnings = runSteps(true);
    ASSERT_EQ(warnings.size(), 3U) << ::testing::PrintToString(warnings);
    EXPECT_TRUE(hasWarning(warnings, "at \"source/main.lua:5\" calls \"os.time\"")) << ::testing::PrintToString(warnings);
    EXPECT_TRUE(hasWarning(warnings, "at \"source/main.lua:6\" calls \"math.random\"")) << ::testing::PrintToString(warnings);
    EXPECT_TRUE(hasWarning(warnings, "at \"source/main.lua:10\" iterates with \"pairs\"")) << ::testing::PrintToString(warnings);
}

TEST_F(DeterminismCheckTest, ChecksNothingOutsideDevelopment) {
    EXPECT_TRUE(runSteps(false).empty());
}

// The checked `pairs` goes on after a `__pairs` that yields, as the one of Lua does.
TEST_F(DeterminismCheckTest, KeepsAYieldOfTheFunctionsItChecks) {
    test::LuaFixture fixture({}, nullptr, test::LuaFixture::Options{.development = true});
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
local waits = setmetatable({}, {__pairs = function() coroutine.yield('waited') return next, {first = 1}, nil end})
local thread = coroutine.create(function()
    local seen
    for key in pairs(waits) do seen = key end
    return seen
end)
local _, first = coroutine.resume(thread)
local _, second = coroutine.resume(thread)
return first .. ' ' .. second
)"), "waited first");
    // clang-format on
}

} // namespace haylen::lua::development
