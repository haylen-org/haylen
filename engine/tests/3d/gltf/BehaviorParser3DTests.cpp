#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

class BehaviorParser3DTest : public ::testing::Test {
  protected:
    using Graph = nodes3d::BehaviorGraphData3D;
    using Type = nodes3d::BehaviorValue3D::Type;

    // The triangle with the extension at the root of its document.
    [[nodiscard]] static GltfDocument3D read(const core::Json& interactivity) {
        test::GltfFiles::File file = test::GltfFiles::triangle();
        file.document["extensionsUsed"] = {"KHR_interactivity"};
        file.document["extensions"] = {{"KHR_interactivity", interactivity}};
        return GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb");
    }

    // The extension with the graphs.
    [[nodiscard]] static core::Json holding(std::vector<core::Json> graphs) {
        core::Json extension = core::Json::object();
        extension["graphs"] = std::move(graphs);
        return extension;
    }

    [[nodiscard]] static Graph readGraph(const core::Json& graph) {
        return read(holding({graph})).behaviors.at(0);
    }

    // The sentence that says why a graph cannot run, after the changes that a JSON merge patch makes to a graph that can.
    [[nodiscard]] static std::string problemOf(const char* patch) {
        core::Json graph = door();
        graph.merge_patch(core::Json::parse(patch));
        const Graph read = readGraph(graph);
        EXPECT_TRUE(read.problem.empty() || read.nodes.empty()) << patch;
        return read.problem;
    }

    [[nodiscard]] static std::optional<GltfReadError3D::Problem> refusalOf(const core::Json& interactivity) {
        try {
            static_cast<void>(read(interactivity));
        } catch (const GltfReadError3D& error) {
            return error.getProblem();
        }

        return std::nullopt;
    }

    // A graph that opens a door once an event of the app tells it to.
    [[nodiscard]] static core::Json door() {
        // clang-format off
        return core::Json::parse(R"({
            "types": [{"signature": "float"}, {"signature": "bool"}, {"signature": "float3"}, {"signature": "ref"}, {"signature": "int"}],
            "name": "door",
            "variables": [{"type": 1, "name": "open"}, {"type": 0, "value": [2.5]}],
            "events": [{"id": "door:open", "name": "Open", "values": {"speed": {"type": 0, "value": [1.5]}, "count": {"type": 4}}}],
            "declarations": [
                {"op": "event/receive"},
                {"op": "pointer/set"},
                {"op": "spawner/spawn", "extension": "VENDOR_spawner", "inputValueSockets": {"place": {"type": 2}}, "outputValueSockets": {"made": {"type": 3}}}
            ],
            "nodes": [
                {"declaration": 0, "configuration": {"event": {"value": [0]}}, "flows": {"out": {"node": 1}}},
                {
                    "declaration": 1,
                    "configuration": {"pointer": {"value": ["/nodes/{node}/translation"]}, "type": {"value": [2]}},
                    "values": {"node": {"type": 3, "value": ["/nodes/0"]}, "value": {"type": 2, "value": [1, 2, 3]}},
                    "flows": {"out": {"node": 2, "socket": "start"}}
                },
                {"declaration": 2, "values": {"place": {"node": 0, "socket": "speed", "type": 0}}}
            ]
        })");
        // clang-format on
    }
};

TEST_F(BehaviorParser3DTest, ReadsEveryPartOfAGraph) {
    const Graph graph = readGraph(door());
    EXPECT_EQ(graph.problem, "");
    EXPECT_EQ(graph.name, "door");
    EXPECT_EQ(graph.types, (std::vector<Type>{Type::Float, Type::Bool, Type::Float3, Type::Ref, Type::Int}));

    ASSERT_EQ(graph.variables.size(), 2U);
    EXPECT_EQ(graph.variables[0].name, "open");
    EXPECT_EQ(graph.variables[0].value.value, nodes3d::BehaviorValue3D::fromBool(false));
    EXPECT_EQ(graph.variables[1].value.value, nodes3d::BehaviorValue3D::fromFloat(2.5));

    ASSERT_EQ(graph.events.size(), 1U);
    EXPECT_EQ(graph.events[0].id, "door:open");
    EXPECT_EQ(graph.events[0].name, "Open");
    ASSERT_EQ(graph.events[0].sockets.size(), 2U);
    EXPECT_EQ(graph.events[0].sockets[0].id, "count");
    EXPECT_EQ(graph.events[0].sockets[1].value.value, nodes3d::BehaviorValue3D::fromFloat(1.5));

    ASSERT_EQ(graph.declarations.size(), 3U);
    EXPECT_EQ(graph.declarations[1].operation, "pointer/set");
    EXPECT_EQ(graph.declarations[2].extension, "VENDOR_spawner");
    ASSERT_EQ(graph.declarations[2].inputs.size(), 1U);
    EXPECT_EQ(graph.declarations[2].inputs[0].value.value.type, Type::Float3);
    ASSERT_EQ(graph.declarations[2].outputs.size(), 1U);
    EXPECT_EQ(graph.declarations[2].outputs[0].id, "made");

    ASSERT_EQ(graph.nodes.size(), 3U);
    EXPECT_EQ(graph.nodes[0].configuration.at("event"), core::Json::array({0}));
    ASSERT_EQ(graph.nodes[1].inputs.size(), 2U);
    EXPECT_EQ(graph.nodes[1].inputs[0].value.pointer, "/nodes/0");
    EXPECT_EQ(graph.nodes[1].inputs[1].value.value, nodes3d::BehaviorValue3D::fromVec3({1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(graph.nodes[0].flows.at(0).socket, "in");
    EXPECT_EQ(graph.nodes[1].flows.at(0).node, 2U);
    EXPECT_EQ(graph.nodes[1].flows.at(0).socket, "start");
    EXPECT_EQ(graph.nodes[2].inputs.at(0).node, 0U);
    EXPECT_EQ(graph.nodes[2].inputs.at(0).socket, "speed");
    EXPECT_EQ(graph.nodes[2].inputs.at(0).type, Type::Float);
}

TEST_F(BehaviorParser3DTest, PicksTheGraphThatTheFileNames) {
    core::Json extension = holding({door(), door()});
    EXPECT_EQ(read(extension).behavior, 0U);
    extension["graph"] = 1;
    EXPECT_EQ(read(extension).behavior, 1U);
    EXPECT_TRUE(GltfReader3D::read(test::GltfFiles::glb(test::GltfFiles::triangle()), "models/triangle.glb").behaviors.empty());
}

TEST_F(BehaviorParser3DTest, RefusesABrokenExtension) {
    EXPECT_EQ(refusalOf(core::Json::object()), GltfReadError3D::Problem::MissingProperty);
    EXPECT_EQ(refusalOf(holding({})), GltfReadError3D::Problem::EmptyElement);
    EXPECT_EQ(refusalOf(holding({core::Json(3)})), GltfReadError3D::Problem::WrongType);

    core::Json extension = holding({door()});
    extension["graph"] = 1;
    EXPECT_EQ(refusalOf(extension), GltfReadError3D::Problem::InvalidIndex);
}

TEST_F(BehaviorParser3DTest, KeepsTheReasonOfAGraphThatBreaksARule) {
    EXPECT_EQ(problemOf(R"({"types": []})"), "The behavior graph needs its \"types\" as a list that is not empty.");
    EXPECT_EQ(problemOf(R"({"types": [{"signature": "float"}, {"signature": "float"}]})"), "The behavior graph lists the type \"float\" twice.");
    EXPECT_EQ(problemOf(R"({"types": [{"signature": "half"}]})"), "The type 0 of the behavior graph has the signature \"half\", which \"KHR_interactivity\" does not define.");
    EXPECT_EQ(problemOf(R"({"types": [{}]})"), "The type 0 of the behavior graph needs a text \"signature\".");
    EXPECT_EQ(problemOf(R"({"types": [7]})"), "The type 0 of the behavior graph is no JSON object.");

    EXPECT_EQ(problemOf(R"({"variables": [{"type": 9}]})"), "The variable 0 of the behavior graph names the type 9, and the graph lists 5.");
    EXPECT_EQ(problemOf(R"({"variables": [{}]})"), "The variable 0 of the behavior graph needs a whole number \"type\" of 0 or more.");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 2, "value": [1, 2]}]})"), "The variable 0 of the behavior graph needs its \"value\" as a list of 3 elements, as the type \"float3\" holds them.");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 0, "value": ["fast"]}]})"), "The variable 0 of the behavior graph needs numbers in its \"value\".");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 1, "value": [1]}]})"), "The variable 0 of the behavior graph needs true or false in its \"value\".");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 4, "value": [2147483648]}]})"), "The variable 0 of the behavior graph needs a whole number of 32 bits in its \"value\".");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 4, "value": [1.5]}]})"), "The variable 0 of the behavior graph needs a whole number of 32 bits in its \"value\".");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 3, "value": ["nodes/0"]}]})"), "The variable 0 of the behavior graph needs a JSON pointer in its \"value\", such as \"/nodes/0\".");
    EXPECT_EQ(problemOf(R"({"variables": [{"type": 3, "value": ["/nodes/~2"]}]})"), "The variable 0 of the behavior graph needs a JSON pointer in its \"value\", such as \"/nodes/0\".");

    EXPECT_EQ(problemOf(R"({"events": [{"id": 4}]})"), "The event 0 of the behavior graph needs a text \"id\".");
    EXPECT_EQ(problemOf(R"({"events": [{"values": {}}]})"), "The event 0 of the behavior graph needs its \"values\" as an object that is not empty.");

    EXPECT_EQ(problemOf(R"({"declarations": [{"extension": "VENDOR_spawner"}]})"), "The declaration 0 of the behavior graph needs a text \"op\".");
    EXPECT_EQ(problemOf(R"({"declarations": [{"op": "math/add", "inputValueSockets": {"a": {"type": 0}}}]})"), "The declaration 0 of the behavior graph gives sockets to the operation \"math/add\", which only an operation of another extension declares.");

    EXPECT_EQ(problemOf(R"({"nodes": [{"declaration": -1}]})"), "The node 0 of the behavior graph needs a whole number \"declaration\" of 0 or more.");
    EXPECT_EQ(problemOf(R"({"nodes": [{"declaration": 0, "configuration": {"event": {"value": []}}}]})"), "The node 0 of the behavior graph needs the value \"event\" of its configuration as an object with a list \"value\".");
    EXPECT_EQ(problemOf(R"({"nodes": [{"declaration": 0, "values": {"a": {"value": [1]}}}]})"), "The input \"a\" of the node 0 of the behavior graph needs a whole number \"type\" of 0 or more.");
    EXPECT_EQ(problemOf(R"({"nodes": [{"declaration": 0, "values": {"a": {"type": 0, "value": [1], "node": 0}}}]})"), "The input \"a\" of the node 0 of the behavior graph takes both a value of its own and the value of a node, and it takes only one of them.");
    EXPECT_EQ(problemOf(R"({"nodes": [{"declaration": 0, "flows": {"out": {}}}]})"), "The node 0 of the behavior graph, in its flow \"out\", needs a whole number \"node\" of 0 or more.");
}

TEST_F(BehaviorParser3DTest, KeepsTheOtherGraphsOfTheFile) {
    core::Json broken = door();
    broken["types"] = core::Json::array();
    const GltfDocument3D document = read(holding({broken, door()}));
    EXPECT_NE(document.behaviors.at(0).problem, "");
    EXPECT_EQ(document.behaviors.at(1).problem, "");
    EXPECT_EQ(document.behaviors.at(1).nodes.size(), 3U);
}

} // namespace haylen::gltf
