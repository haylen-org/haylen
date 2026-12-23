#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"
#include "support/BehaviorGraphBuilder.hpp"
#include "support/RecordingBehaviorTarget.hpp"

namespace haylen::nodes3d {

// Checks behavior graphs against the rules of `KHR_interactivity` before any player runs them.
class BehaviorGraph3DTest : public ::testing::Test {
  protected:
    using Type = BehaviorValue3D::Type;

    void expectRefused(std::string_view sentence) const {
        try {
            static_cast<void>(builder.compile());
            FAIL() << "The graph compiled.";
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string_view(error.what()), sentence);
        }
    }

    test::BehaviorGraphBuilder builder;
};

TEST_F(BehaviorGraph3DTest, FindsVariablesAndEventsByTheirNames) {
    BehaviorGraphData3D& data = builder.getData();
    data.variables = {{.name = "score", .value = {.value = BehaviorValue3D::fromInt(3)}}, {.name = "open", .value = {.value = BehaviorValue3D::fromBool(true)}}};
    data.events = {{.id = "door"}, {}};
    const std::shared_ptr<const BehaviorGraph3D> graph = builder.compile();
    EXPECT_EQ(graph->findVariable("open"), 1U);
    EXPECT_FALSE(graph->findVariable("closed").has_value());
    EXPECT_EQ(graph->findEvent("door"), 0U);
    EXPECT_FALSE(graph->findEvent("").has_value()) << "An event without an id is only for the graph.";
}

TEST_F(BehaviorGraph3DTest, TakesValuesOnlyFromEarlierNodes) {
    const std::size_t node = builder.add("math/neg");
    builder.link(node, "a", node);
    expectRefused("The node 0 of the behavior graph, \"math/neg\", takes its input \"a\" from the node 0, and a node takes values only from the ones before it.");
}

TEST_F(BehaviorGraph3DTest, TakesOnlyOutputsThatExist) {
    const std::size_t pi = builder.add("math/Pi");
    const std::size_t node = builder.add("math/neg");
    builder.link(node, "a", pi, "result");
    expectRefused("The node 1 of the behavior graph, \"math/neg\", takes its input \"a\" from the output \"result\" of the node 0, which has no such output.");
}

TEST_F(BehaviorGraph3DTest, ChecksTheTypeThatAnInputWrites) {
    const std::size_t pi = builder.add("math/Pi");
    const std::size_t node = builder.add("math/neg");
    builder.link(node, "a", pi);
    builder.getData().nodes[node].inputs[0].type = Type::Int;
    expectRefused("The node 1 of the behavior graph, \"math/neg\", gives its input \"a\" the type \"int\", and the output it takes has the type \"float\".");
}

TEST_F(BehaviorGraph3DTest, LeadsFlowsOnlyToLaterNodes) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t sequence = builder.add("flow/sequence");
    builder.flow(start, "out", sequence);
    builder.flow(sequence, "a", start);
    expectRefused("The flow \"a\" of the node 1 of the behavior graph leads to the node 0, and a flow leads only to a node after its own.");
}

TEST_F(BehaviorGraph3DTest, KnowsTheOperationsThatItDeclares) {
    builder.add("math/guess");
    expectRefused("The behavior graph declares the operation \"math/guess\", which \"KHR_interactivity\" does not define, without the extension that defines it.");
}

TEST_F(BehaviorGraph3DTest, DeclaresAnOperationOnce) {
    builder.add("math/Pi");
    BehaviorGraphData3D& data = builder.getData();
    data.declarations.push_back(data.declarations[0]);
    expectRefused("The behavior graph declares the operation \"math/Pi\" twice with the same inputs.");
}

TEST_F(BehaviorGraph3DTest, NamesTheDeclarationThatANodeLacks) {
    builder.add("math/Pi");
    builder.getData().nodes[0].declaration = 4;
    expectRefused("The node 0 of the behavior graph names the declaration 4, and the graph holds 1.");
}

TEST_F(BehaviorGraph3DTest, KeepsTheIdsOfEventsApart) {
    builder.getData().events = {{.id = "door"}, {.id = "door"}};
    expectRefused("The behavior graph holds two events with the id \"door\", which each need one of their own.");
    builder.getData().events = {{.id = "door", .sockets = {{.id = "event", .value = {.value = BehaviorValue3D::fromInt(0)}}}}};
    expectRefused("The event 0 of the behavior graph holds a value named \"event\", which is the reference that the graph gives every event.");
}

TEST_F(BehaviorGraph3DTest, SaysWhyAGraphOfAFileCannotRun) {
    builder.add("math/Pi");
    builder.getData().problem = "The graph 0 of the file lacks its types.";
    expectRefused("The graph 0 of the file lacks its types.");
}

TEST_F(BehaviorGraph3DTest, NeedsTheConfigurationOfItsOperations) {
    const std::size_t node = builder.add("variable/get");
    builder.configure(node, "variable", 0);
    expectRefused("The node 0 of the behavior graph, \"variable/get\", needs a whole number \"variable\" in its configuration from 0 to below 0.");
}

TEST_F(BehaviorGraph3DTest, SaysWhatIsWrongWithAPointer) {
    builder.getData().types = {Type::Float3};
    const std::size_t node = builder.add("pointer/get");
    builder.configure(node, "pointer", "nodes/0/translation");
    builder.configure(node, "type", 0);
    expectRefused("The node 0 of the behavior graph, \"pointer/get\", has a pointer that nothing can follow. The pointer \"nodes/0/translation\" starts without a slash.");
}

// A node of an extension that the engine does not know gives the defaults of the outputs that the file declares, and its flows lead nowhere, while the rest of the graph runs.
TEST_F(BehaviorGraph3DTest, RunsAroundTheOperationsOfUnknownExtensions) {
    BehaviorGraphData3D& data = builder.getData();
    const std::size_t unknown = builder.add("spawner/count", "EXT_spawner");
    data.declarations[0].outputs = {{.id = "count", .value = {.value = BehaviorValue3D::fromInt(0)}}};
    const std::size_t start = builder.add("event/onStart");
    builder.flow(start, "out", builder.addReport(unknown, "count", Type::Int));
    test::RecordingBehaviorTarget target;
    BehaviorPlayer3D player(builder.compile(), target);
    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 1U);
    EXPECT_EQ(target.sent[0].values.at(0).getInt(), 0);
}

} // namespace haylen::nodes3d
