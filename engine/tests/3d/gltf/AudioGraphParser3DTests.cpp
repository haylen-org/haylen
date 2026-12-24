#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "3d/gltf/AudioGraphParser3D.hpp"
#include "haylen/3d/gltf/GltfAudioGraph3D.hpp"
#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Reads an audio graph of a file with one source and one emitter, a source and a tone that a gain mixes before a filter.
class AudioGraphParser3DTest : public ::testing::Test {
  protected:
    // The graph after the changes of a JSON merge patch.
    [[nodiscard]] static GltfAudioGraph3D read(const char* patch = "{}") {
        // clang-format off
        core::Json graph = core::Json::parse(R"({
            "name": "siren",
            "nodes": [
                {"kind": "oscillator", "params": {"type": "square", "frequency": 220.0}},
                {"kind": "gain", "params": {"gain": 0.5}},
                {"kind": "lowpass", "params": {"frequency": 800.0}, "bypass": true},
                {"kind": "gain"}
            ],
            "connections": [{"from": {"node": 0}, "to": {"node": 1}}, {"from": {"node": 1}, "to": {"node": 2}}, {"from": {"node": 2}, "to": {"node": 3}}],
            "inputs": [{"source": 0, "node": 1}],
            "outputs": [{"node": 3, "emitter": 0}]
        })");
        // clang-format on
        graph.merge_patch(core::Json::parse(patch));
        return AudioGraphParser3D::parse(graph, {.sources = 1, .emitters = 1});
    }
};

TEST_F(AudioGraphParser3DTest, ReadsTheNodesAndLinksOfAGraph) {
    const GltfAudioGraph3D read = AudioGraphParser3DTest::read();
    ASSERT_EQ(read.problem, "");
    EXPECT_EQ(read.graph.name, "siren");
    ASSERT_EQ(read.graph.nodes.size(), 4U);
    EXPECT_EQ(read.graph.nodes[0].waveform, audio::SoundGraph::Waveform::Square);
    EXPECT_EQ(read.graph.nodes[0].frequency, 220.0F);
    EXPECT_EQ(read.graph.nodes[1].gain, 0.5F);
    EXPECT_TRUE(read.graph.nodes[2].bypass);
    ASSERT_EQ(read.graph.connections.size(), 3U);
    EXPECT_EQ(read.graph.connections[1].from.node, 1U);
    EXPECT_EQ(read.graph.connections[1].to.node, 2U);
    ASSERT_EQ(read.graph.inputs.size(), 1U);
    EXPECT_EQ(read.graph.inputs[0].to.node, 1U);
    ASSERT_EQ(read.graph.outputs.size(), 1U);
    EXPECT_EQ(read.graph.outputs[0].from.node, 3U);
}

// A graph that breaks a rule keeps only its name beside the sentence that says what to change, so its file still loads.
TEST_F(AudioGraphParser3DTest, SaysWhyAGraphDoesNotPlay) {
    // clang-format off
    const std::vector<std::pair<const char*, std::string>> cases{
        {R"({"nodes": []})", "The audio graph needs at least one node in its \"nodes\"."},
        {R"({"nodes": [{"kind": "reverb"}]})", "The node 0 of the audio graph holds \"reverb\" in its \"kind\", which \"KHR_audio_graph\" does not define."},
        {R"({"connections": [{"from": {"node": 1}, "to": {"node": 9}}]})", "The connection 0 of the audio graph needs a whole number \"node\" from 0 and below 4."},
        {R"({"connections": [{"from": {"node": -1}, "to": {"node": 1}}]})", "The connection 0 of the audio graph needs a whole number \"node\" from 0 and below 4."},
        {R"({"connections": [{"from": {"node": 1}, "to": {"node": 0}}]})", "The connection 0 of the audio graph feeds the node 0, an oscillator, which takes no input."},
        {R"({"inputs": [{"source": 1, "node": 1}]})", "The input 0 of the audio graph needs a whole number \"source\" from 0 and below 1."},
        {R"({"outputs": [{"node": 3, "emitter": 1}]})", "The output 0 of the audio graph needs a whole number \"emitter\" from 0 and below 1."},
        // The node 1 follows the node 3, which feeds itself.
        {R"({"connections": [{"from": {"node": 3}, "to": {"node": 3}}, {"from": {"node": 3}, "to": {"node": 1}}]})", "The connections of the audio graph lead from the node 3 back to it, which no audio graph may do."},
    };
    // clang-format on
    for (const auto& [patch, problem] : cases) {
        const GltfAudioGraph3D read = AudioGraphParser3DTest::read(patch);
        EXPECT_EQ(read.problem, problem) << patch;
        EXPECT_EQ(read.graph.name, "siren") << patch;
        EXPECT_TRUE(read.graph.nodes.empty()) << patch;
    }
}

} // namespace haylen::gltf
