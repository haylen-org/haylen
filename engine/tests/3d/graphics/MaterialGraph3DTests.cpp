#include "haylen/3d/graphics/MaterialGraph3D.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The graphs of materials that tools build in code and write as the `.materialgraph` files that the shader compiler reads.
class MaterialGraph3DTest : public ::testing::Test {
  protected:
    using Graph = MaterialGraph3D;

    // The messages of the problems of the graph whose file holds the text.
    [[nodiscard]] static std::vector<std::string> findProblems(std::string_view text) {
        std::vector<std::string> messages;
        for (const Graph::Problem& problem : Graph::parse(text, "test.materialgraph").findProblems()) {
            messages.push_back(problem.message);
        }

        return messages;
    }
};

TEST_F(MaterialGraph3DTest, WritesTheFileThatTheCompilerReads) {
    Graph graph;
    graph.addParameter("tint", {.type = Graph::ValueType::Vec3, .color = true, .group = "Look"});
    graph.addParameter("albedo", {.type = Graph::ValueType::Texture});
    graph.addParameter("wear", {.range = math::FloatRange{0.0F, 2.0F}, .unit = "m"});
    graph.addFunction("lift", {.inputs = {{"x", Graph::ValueType::Float}}, .returns = Graph::ValueType::Float, .code = "float y = x * 2.0;\nreturn y;"});
    graph.addSubgraph("double", {.inputs = {{"x", Graph::ValueType::Float}}, .outputs = {{"y", Graph::ValueType::Float}}});
    EXPECT_EQ(graph.addNode("input", {.id = "in", .name = "x", .subgraph = "double"}), "in");
    graph.addNode("return", {.id = "back", .inputs = {{"y", Graph::Link{.node = "in"}}}, .subgraph = "double"});
    const std::string color = graph.addNode("texture", {.texture = "albedo"});
    const std::string tinted = graph.addNode("multiply", {.inputs = {{"a", Graph::Link{.node = color, .channels = "rgb"}}, {"b", Graph::Link{.parameter = "tint"}}}});
    graph.addNode("surface", {.id = "out", .inputs = {{"baseColor", Graph::Link{.node = tinted}}, {"roughness", 0.6F}, {"emission", math::Vec3{0.1F, 0.0F, 0.0F}}}});
    graph.removeInput("out", "emission");
    graph.setFeatures(std::vector<std::string>{"shadows", "skinning"});

    EXPECT_EQ(color, "texture1");
    EXPECT_EQ(tinted, "multiply2");
    // clang-format off
    EXPECT_EQ(graph.getDocument(), core::Json::parse(R"({
        "features": ["shadows", "skinning"],
        "parameters": {
            "tint": {"type": "vec3", "color": true, "group": "Look"},
            "albedo": {"type": "texture"},
            "wear": {"type": "float", "range": [0, 2], "unit": "m"}
        },
        "functions": {"lift": {"inputs": {"x": "float"}, "returns": "float", "code": ["float y = x * 2.0;", "return y;"]}},
        "subgraphs": {"double": {"inputs": {"x": "float"}, "outputs": {"y": "float"}, "nodes": {
            "in": {"type": "input", "name": "x"},
            "back": {"type": "return", "inputs": {"y": {"node": "in"}}}
        }}},
        "nodes": {
            "texture1": {"type": "texture", "texture": "albedo"},
            "multiply2": {"type": "multiply", "inputs": {"a": {"node": "texture1", "channels": "rgb"}, "b": {"parameter": "tint"}}},
            "out": {"type": "surface", "inputs": {"baseColor": {"node": "multiply2"}, "roughness": 0.6}}
        }
    })"));
    // clang-format on
    EXPECT_TRUE(graph.findProblems().empty());
    EXPECT_EQ(Graph::parse(graph.getText(), "copy.materialgraph").getText(), graph.getText());

    // A node that leaves takes the links that read it along, so the graph stays whole.
    graph.removeNode(tinted);
    EXPECT_TRUE(graph.findProblems().empty());
    EXPECT_EQ(graph.getDocument().at("nodes").at("out").at("inputs"), core::Json::parse(R"({"roughness": 0.6})"));
}

TEST_F(MaterialGraph3DTest, NamesTheNodeOfEveryMistakeBeforeTheCompilerReadsIt) {
    struct Case {
        std::string_view text;
        std::string_view problem;
    };

    // clang-format off
    const std::vector<Case> cases{
        {R"({"nodes": {}})", "The graph has 0 outputs"},
        {R"({"nodes": {"out": {"type": "surface", "inputs": {"baseColor": {"node": "gone"}}}}})", R"(The input "baseColor" of the node "out" reads the node "gone")"},
        {R"({"nodes": {"out": {"type": "surface", "inputs": {"baseColor": {"parameter": "tint"}}}}})", R"(The input "baseColor" of the node "out" reads the parameter "tint")"},
        {R"({"parameters": {"map": {"type": "texture"}}, "nodes": {"out": {"type": "surface", "inputs": {"baseColor": {"parameter": "map"}}}}})", R"(Read it with a node of the type "texture".)"},
        {R"({"nodes": {"map": {"type": "texture", "texture": "albedo"}, "out": {"type": "surface"}}})", R"(The "texture" of the node "map" names no parameter)"},
        {R"({"nodes": {"at": {"type": "uv"}, "out": {"type": "surface", "inputs": {"alpha": {"node": "at", "channels": "xg"}}}}})", R"(picks the channels "xg")"},
        {R"({"nodes": {"a": {"type": "sin", "inputs": {"x": {"node": "b"}}}, "b": {"type": "cos", "inputs": {"x": {"node": "a"}}}, "out": {"type": "surface", "inputs": {"alpha": {"node": "a"}}}}})", R"(The links between the nodes "a", "b" form a cycle)"},
    };
    // clang-format on
    for (const Case& example : cases) {
        const std::vector<std::string> problems = findProblems(example.text);
        ASSERT_EQ(problems.size(), 1U) << example.text;
        EXPECT_NE(problems.front().find(example.problem), std::string::npos) << problems.front();
    }
}

} // namespace haylen::graphics3d
