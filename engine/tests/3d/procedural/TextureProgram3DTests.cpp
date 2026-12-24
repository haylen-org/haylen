#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/procedural/TextureGraphParser3D.hpp"
#include "3d/procedural/TextureProgram3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// Compiles graphs of `KHR_texture_procedurals` from their JSON and computes one texel of them.
class TextureProgram3DTest : public ::testing::Test {
  protected:
    // A graph whose node 0 gives the texture coordinates to the node under test, which feeds the only output of the graph.
    [[nodiscard]] static core::Json makeExtension(core::Json node) {
        core::Json output{{"type", node.at("outputs").at("out").at("type")}, {"node", 1U}};
        core::Json coordinates{{"nodetype", "texcoord"}, {"outputs", {{"out", {{"type", "vector2"}}}}}};
        core::Json graph{{"nodes", core::Json::array({std::move(coordinates), std::move(node)})}, {"outputs", {{"out", std::move(output)}}}};
        return {{"procedurals", core::Json::array({std::move(graph)})}};
    }

    [[nodiscard]] static TextureProgram3D compile(const core::Json& extension) {
        return TextureProgram3D::compile(TextureGraphParser3D::readGraph(extension, 0), "", TextureGraphParser3D::readDefinitions(extension));
    }

    [[nodiscard]] static TextureProgram3D::Texel run(const TextureProgram3D& program, math::Vec2 point) {
        std::vector<TextureProgram3D::Texel> memory;
        std::array<TextureProgram3D::Texel, 1> result{};
        program.run(std::array{point}, {}, memory, result);
        return result[0];
    }

    // The sentence of the failure of an extension, or an empty one for a graph that compiles.
    [[nodiscard]] static std::string refuse(const core::Json& extension) {
        try {
            static_cast<void>(compile(extension));
        } catch (const std::invalid_argument& failure) {
            return failure.what();
        }

        return {};
    }
};

// The values of the noises come from the shaders of the node library that the nodes belong to, run on a GPU at the same point, and the others follow from the definitions of the nodes.
TEST_F(TextureProgram3DTest, ComputesTheNodesAsTheirLibraryDefinesThem) {
    struct Case {
        const char* node;
        std::vector<float> values;
    };

    // clang-format off
    const std::vector<Case> cases{
        {R"({"nodetype": "add", "inputs": {"in1": {"type": "color3", "value": [0.1, 0.2, 0.3]}, "in2": {"type": "float", "value": 0.5}}, "outputs": {"out": {"type": "color3"}}})", {0.6F, 0.7F, 0.8F}},
        {R"({"nodetype": "hsvtorgb", "inputs": {"in": {"type": "color3", "value": [0.333333, 1, 1]}}, "outputs": {"out": {"type": "color3"}}})", {0.0F, 1.0F, 0.0F}},
        {R"({"nodetype": "smoothstep", "inputs": {"in": {"type": "float", "value": 0.25}}, "outputs": {"out": {"type": "float"}}})", {0.15625F}},
        {R"({"nodetype": "rotate2d", "inputs": {"in": {"type": "vector2", "value": [1, 0]}, "amount": {"type": "float", "value": 90}}, "outputs": {"out": {"type": "vector2"}}})", {0.0F, -1.0F}},
        {R"({"nodetype": "ifgreater", "inputs": {"value1": {"type": "float", "value": 1}, "value2": {"type": "float", "value": 2}, "in1": {"type": "float", "value": 7}, "in2": {"type": "float", "value": 9}}, "outputs": {"out": {"type": "float"}}})", {9.0F}},
        {R"({"nodetype": "overlay", "inputs": {"fg": {"type": "color3", "value": [0.2, 0.6, 1]}, "bg": {"type": "color3", "value": [0.25, 0.75, 0.5]}}, "outputs": {"out": {"type": "color3"}}})", {0.1F, 0.8F, 1.0F}},
        {R"({"nodetype": "ramplr", "inputs": {"valuel": {"type": "float", "value": 2}, "valuer": {"type": "float", "value": 4}, "texcoord": {"type": "vector2", "node": 0}}, "outputs": {"out": {"type": "float"}}})", {2.3270833F}},
        {R"({"nodetype": "checkerboard", "inputs": {"color1": {"type": "color3", "value": [1, 0, 0]}, "color2": {"type": "color3", "value": [0, 0, 1]}, "uvtiling": {"type": "vector2", "value": [1, 2]}, "texcoord": {"type": "vector2", "node": 0}}, "outputs": {"out": {"type": "color3"}}})", {1.0F, 0.0F, 0.0F}},
        {R"({"nodetype": "noise2d", "inputs": {"texcoord": {"type": "vector2", "node": 0}}, "outputs": {"out": {"type": "vector4"}}})", {-0.11739F, 0.31222F, -0.17327F, -0.24241F}},
        {R"({"nodetype": "fractal2d", "inputs": {"octaves": {"type": "integer", "value": 3}, "texcoord": {"type": "vector2", "node": 0}}, "outputs": {"out": {"type": "vector4"}}})", {-0.48929F, 0.40383F, 0.17905F, -0.25791F}},
        {R"({"nodetype": "cellnoise2d", "inputs": {"texcoord": {"type": "vector2", "node": 0}}, "outputs": {"out": {"type": "float"}}})", {0.86031F}},
        {R"({"nodetype": "worleynoise2d", "inputs": {"texcoord": {"type": "vector2", "node": 0}}, "outputs": {"out": {"type": "vector3"}}})", {0.76638F, 0.84723F, 0.9451F}},
    };
    // clang-format on

    for (const Case& test : cases) {
        SCOPED_TRACE(test.node);
        const TextureProgram3D program = compile(makeExtension(core::Json::parse(test.node)));
        ASSERT_EQ(program.getLanes(), test.values.size());
        const TextureProgram3D::Texel texel = run(program, {0.1635417F, 0.9052083F});
        for (std::size_t lane = 0; lane < test.values.size(); ++lane) {
            EXPECT_NEAR(texel[lane], test.values[lane], 1e-4F) << lane;
        }
    }
}

TEST_F(TextureProgram3DTest, RunsANodeThatTheFileDefinesItself) {
    // clang-format off
    core::Json extension = makeExtension(core::Json::parse(R"({"nodetype": "fade", "inputs": {"share": {"type": "float", "value": 0.25}}, "outputs": {"out": {"type": "float"}}})"));
    extension["procedural_definitions"] = core::Json::parse(R"([
        {"nodetype": "nodedef", "node": "fade", "inputs": {"in": {"type": "float", "value": 8}, "share": {"type": "float", "value": 1}}, "outputs": {"out": {"type": "float"}}},
        {"nodetype": "nodegraph", "nodedef": 0, "nodes": [
            {"nodetype": "multiply", "inputs": {"in1": {"type": "float", "input": "in"}, "in2": {"type": "float", "input": "share"}}, "outputs": {"out": {"type": "float"}}}
        ], "outputs": {"out": {"type": "float", "node": 0}}}
    ])");
    // clang-format on
    EXPECT_FLOAT_EQ(run(compile(extension), {})[0], 2.0F);
}

// A file is hostile input, so a graph that never ends, that grows without bound or that a texture cannot show is refused with a sentence that says what it holds.
TEST_F(TextureProgram3DTest, RefusesTheGraphsThatNoTextureShows) {
    struct Case {
        const char* node;
        const char* sentence;
    };

    // clang-format off
    const std::vector<Case> cases{
        {R"({"nodetype": "add", "inputs": {"in1": {"type": "float", "node": 1}}, "outputs": {"out": {"type": "float"}}})", "its node 1 reads its own result."},
        {R"({"nodetype": "add", "inputs": {"in1": {"type": "float", "node": 9}}, "outputs": {"out": {"type": "float"}}})", "the port \"in1\" of its node 1 reads the node 9, which the graph does not hold."},
        {R"({"nodetype": "melt", "outputs": {"out": {"type": "float"}}})", "its node 1 is a \"melt\", which Haylen does not paint."},
        {R"({"nodetype": "time", "outputs": {"out": {"type": "float"}}})", "its node 1 reads the time."},
        {R"({"nodetype": "fractal2d", "inputs": {"octaves": {"type": "integer", "value": 1000000}}, "outputs": {"out": {"type": "float"}}})", "its node 1 sums octaves of noise that are no fixed count up to 32."},
    };
    // clang-format on

    for (const Case& test : cases) {
        EXPECT_EQ(refuse(makeExtension(core::Json::parse(test.node))), test.sentence);
    }

    // clang-format off
    core::Json extension = makeExtension(core::Json::parse(R"({"nodetype": "echo", "outputs": {"out": {"type": "float"}}})"));
    extension["procedural_definitions"] = core::Json::parse(R"([
        {"nodetype": "nodedef", "node": "echo", "outputs": {"out": {"type": "float"}}},
        {"nodetype": "nodegraph", "nodedef": 0, "nodes": [{"nodetype": "echo", "outputs": {"out": {"type": "float"}}}], "outputs": {"out": {"type": "float", "node": 0}}}
    ])");
    // clang-format on
    EXPECT_EQ(refuse(extension), "its node 0 is a \"echo\", whose definitions use each other more than 8 times deep.");

    // Every output of a node that separates a value takes memory of its own, and every step keeps the name of its node.
    core::Json outputs = core::Json::array();
    for (std::size_t output = 0; output < TextureGraphParser3D::kMaxPorts; ++output) {
        outputs.push_back({{"name", "outx"}, {"type", "float"}});
    }

    core::Json wide = makeExtension(core::Json::parse(R"({"nodetype": "separate2", "outputs": {"out": {"type": "float"}}})"));
    core::Json& graph = wide["procedurals"][0];
    for (std::size_t node = 1; node <= TextureProgram3D::kMaxNodes / TextureGraphParser3D::kMaxPorts; ++node) {
        const core::Json input{{"type", "float"}, {"node", node - 1}, {"output", 0U}};
        graph["nodes"][node] = {{"nodetype", "separate2"}, {"inputs", {{"in", input}}}, {"outputs", outputs}};
        graph["outputs"]["out"] = {{"type", "float"}, {"node", node}, {"output", 0U}};
    }

    EXPECT_EQ(refuse(wide), "it runs more than 4096 nodes.");
    graph["nodes"][0]["name"] = std::string(TextureGraphParser3D::kMaxNameLength + 1, 'a');
    EXPECT_EQ(refuse(wide), "it holds a name of more than 1024 characters.");
}

} // namespace haylen::procedural3d
