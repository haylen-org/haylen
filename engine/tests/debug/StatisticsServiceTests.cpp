#include <gtest/gtest.h>

#include <memory>
#include <string_view>

#include "ScoutPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/StatisticsClient.hpp"
#include "haylen/debug/Stats.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::debug {

// A plugin reads the numbers that the statistics window shows, each with its name and its unit.
class StatisticsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(5);
        scout = fixture.engine().findObject(core::Names::intern(TEST_SCOUT_SERVICE));
    }

    [[nodiscard]] TestScoutFinding find(std::string_view name) const {
        TestScoutFinding finding{};
        core::ContractGuard::Collector failure;
        const HaylenResult result = static_cast<const TestScoutTable*>(scout.table)->find(scout.self, core::ContractValues::toC(name), &finding, failure.getError());
        EXPECT_EQ(result, HAYLEN_RESULT_OK) << failure.getMessage();
        return finding;
    }

    void expectNumber(std::string_view name, double number, StatisticsClient::Unit unit) const {
        const TestScoutFinding finding = find(name);
        EXPECT_TRUE(finding.found) << name;
        EXPECT_EQ(finding.number, number) << name;
        EXPECT_EQ(static_cast<StatisticsClient::Unit>(finding.unit), unit) << name;
    }

    // clang-format off
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Scout", "identifier": "com.haylen.app.scout"})"}}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) {
        set.add("c-scout", &haylen_plugin_c_scout);
    })};
    // clang-format on
    HaylenObject scout{};
};

TEST_F(StatisticsServiceTest, APluginOfCReadsTheNumbersOfTheWindowWithTheirUnits) {
    using Unit = StatisticsClient::Unit;
    const Stats stats = fixture.engine().getService<DebugPlugin>().captureStats(fixture.engine());
    expectNumber("frame.fps", stats.frame.fps, Unit::FramesPerSecond);
    expectNumber("frame.onePercentLow", stats.frame.onePercentLow, Unit::Seconds);
    expectNumber("rendering.drawCalls", static_cast<double>(stats.rendering.get("drawCalls")), Unit::Count);
    expectNumber("rendering.uploadedBytes", static_cast<double>(stats.rendering.get("uploadedBytes")), Unit::Bytes);
    expectNumber("memory.textures", static_cast<double>(stats.memory.textures), Unit::Bytes);
    expectNumber("eventLoop.pending", stats.eventLoop.pending ? 1.0 : 0.0, Unit::Flag);
    EXPECT_TRUE(find("buses.master.voices").found);
    EXPECT_FALSE(find("rendering.teapots").found);
}

// A service that follows the performance reads the numbers over and over, so the engine keeps the room of the last list.
TEST_F(StatisticsServiceTest, ReadingAgainAllocatesNothing) {
    static_cast<void>(find("frame.fps"));
    static_cast<void>(find("frame.fps"));
    const test::AllocationTracker tracker;
    static_cast<void>(find("frame.fps"));
    EXPECT_EQ(tracker.getAllocations(), 0U);
}

} // namespace haylen::debug
