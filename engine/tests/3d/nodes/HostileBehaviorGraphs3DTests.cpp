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

// A damaged graph either plays or says which rule it breaks, and never takes the app with it. Each value takes two of the damages by its place, so a graph meets every one of them.
TEST_P(HostileBehaviorGraphs3DTest, SurvivesTheDamageOfEveryValue) {
    core::Json graph = readGraph();
    const std::array<core::Json, 6> damages{core::Json(nullptr), core::Json(-1), core::Json(1.7e308), core::Json(std::int64_t{4294967296}), core::Json("/nodes/{a}/{"), core::Json::array({1e300, "x", core::Json::object()})};
    constexpr std::size_t kDamagesOfAValue = 2;
    const core::Json leaves = graph.flatten();
    std::size_t next = 0;
    std::size_t refused = 0;
    for (const auto& leaf : leaves.items()) {
        core::Json& place = graph.at(core::Json::json_pointer(leaf.key()));
        const core::Json whole = place;
        for (std::size_t count = 0; count < kDamagesOfAValue; ++count) {
            place = damages[next];
            next = (next + 1) % damages.size();
            refused += test::BehaviorGraphRun::play(graph).empty() ? 0U : 1U;
        }

        place = whole;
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
