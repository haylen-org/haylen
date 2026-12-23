#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "audio/ChannelMatrix.hpp"
#include "audio/SoundGraphNode.hpp"
#include "audio/SoundGraphSource.hpp"
#include "audio/SoundGraphState.hpp"
#include "haylen/audio/SoundGraph.hpp"

namespace haylen::audio {

// Makes the sound of one emitter of a set of sound graphs, from the sources and the nodes that feed it alone, one block at a time in the order that each one needs what it reads.
class SoundGraphRenderer final {
  public:
    static constexpr std::size_t kBlockFrames = 256;

    SoundGraphRenderer(const SoundGraphSet& set, std::size_t emitter, std::uint32_t streamRate);

    [[nodiscard]] std::uint32_t getChannels() const noexcept {
        return channels;
    }

    // The sources that feed the emitter by their places in the set, and whether an oscillator does, which never ends.
    [[nodiscard]] std::span<const std::size_t> getSources() const noexcept {
        return sourcePlaces;
    }
    [[nodiscard]] bool hasOscillator() const noexcept {
        return oscillates;
    }

    // Makes the next block of at most `kBlockFrames` with the values that the state holds now, tells the state how far the sources came, and returns whether the emitter still sounds: a source or an oscillator feeds it, or its delays ring out.
    bool render(SoundGraphState& state, std::span<float> output);

  private:
    // What a stage hands to an input of another one, with its channels converted to those of the input.
    struct Edge {
        std::size_t stage = 0;
        ChannelMatrix matrix{};
    };

    // A source or a node, by its place in the lists of what the renderer reads of the state, with its channels and its block.
    struct Stage {
        std::optional<std::size_t> source{};
        std::optional<std::size_t> node{};
        std::uint32_t channels = 1;
        std::vector<Edge> inputs{};
        std::vector<float> samples{};
    };

    // What an output of a stage hands on: every channel of it, or one channel for an output of a splitter.
    struct Feed {
        std::size_t stage = 0;
        std::optional<std::uint32_t> channel{};
        std::size_t input = 0;
    };

    [[nodiscard]] std::size_t addSource(const SoundGraphSet& set, std::size_t source);
    [[nodiscard]] std::size_t addNode(const SoundGraphSet& set, SoundGraphState::NodePlace place);
    [[nodiscard]] Feed makeFeed(const SoundGraphSet& set, std::size_t graph, SoundGraph::Port port);
    [[nodiscard]] std::uint32_t countChannels(const Feed& feed) const;
    [[nodiscard]] Edge connect(const Feed& feed, std::uint32_t target, SoundGraph::ChannelInterpretation interpretation) const;
    [[nodiscard]] static bool isSplitter(const SoundGraph::Node& node) noexcept {
        return node.kind == SoundGraph::Kind::ChannelSplitter;
    }

    std::uint32_t rate;
    std::uint32_t channels = 1;
    bool oscillates = false;
    std::vector<Stage> stages;
    std::vector<Edge> outputs;
    std::vector<std::size_t> sourcePlaces;
    std::vector<SoundGraphSource> readers;
    std::vector<SoundGraphState::Source> sourceStates;
    std::vector<SoundGraphState::NodePlace> nodePlaces;
    std::vector<SoundGraphNode> processors;
    std::vector<SoundGraphState::Parameters> parameters;
    std::map<std::size_t, std::size_t> sourceStages;
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> nodeStages;

    // The frames that the nodes ring for after their last input, and those since the last source sounded.
    std::uint64_t tail = 0;
    std::uint64_t quiet = 0;
};

} // namespace haylen::audio
