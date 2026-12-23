#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>

#include "haylen/core/Json.hpp"
#include "support/BehaviorGraphRun.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::nodes3d {

// Plays the behavior graphs of the test data as they are and with every value of them damaged.
class HostileBehaviorGraphs3DTest : public ::testing::TestWithParam<const char*> {
  protected:
    [[nodiscard]] static core::Json readGraph() {
        return core::Json::parse(test::TestFiles::readText(test::TestPaths::getData() / "behaviors" / std::format("{}.json", GetParam())));
    }
};

INSTANTIATE_TEST_SUITE_P(Graphs, HostileBehaviorGraphs3DTest, ::testing::Values("math", "flows", "objects"), [](const auto& test) { return std::string(test.param); });

TEST_P(HostileBehaviorGraphs3DTest, PlaysEveryOperationOfTheEngine) {
    EXPECT_EQ(test::BehaviorGraphRun::play(readGraph()), "");
}

// A damaged graph either plays or says which rule it breaks, and never takes the app with it.
TEST_P(HostileBehaviorGraphs3DTest, SurvivesTheDamageOfEveryValue) {
    const core::Json graph = readGraph();
    const std::array<core::Json, 6> damages{core::Json(nullptr), core::Json(-1), core::Json(1.7e308), core::Json(std::int64_t{4294967296}), core::Json("/nodes/{a}/{"), core::Json::array({1e300, "x", core::Json::object()})};
    const core::Json leaves = graph.flatten();
    std::size_t refused = 0;
    for (const auto& [pointer, value] : leaves.items()) {
        const core::Json::json_pointer place(pointer);
        for (const core::Json& damage : damages) {
            core::Json damaged = graph;
            damaged.at(place) = damage;
            refused += test::BehaviorGraphRun::play(damaged).empty() ? 0U : 1U;
        }
    }

    EXPECT_GT(refused, leaves.size()) << "Most of the damages break a rule.";
}

// The nodes of a graph name what its lists hold, so one without a list says what they lack.
TEST_P(HostileBehaviorGraphs3DTest, RefusesAGraphWithoutOneOfItsLists) {
    const core::Json graph = readGraph();
    for (const char* list : {"types", "events", "declarations"}) {
        core::Json damaged = graph;
        damaged.erase(list);
        EXPECT_NE(test::BehaviorGraphRun::play(damaged), "") << list;
    }

    EXPECT_EQ(test::BehaviorGraphRun::play(core::Json::object()), "");
}

} // namespace haylen::nodes3d
