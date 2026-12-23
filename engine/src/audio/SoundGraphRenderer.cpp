#include "audio/SoundGraphRenderer.hpp"

#include <algorithm>
#include <utility>

namespace haylen::audio {

SoundGraphRenderer::SoundGraphRenderer(const SoundGraphSet& set, std::size_t emitter, std::uint32_t streamRate) : rate(streamRate) {
    std::vector<std::pair<Feed, SoundGraph::ChannelInterpretation>> feeds;
    const SoundGraphSet::Emitter& heard = set.emitters.at(emitter);
    for (const std::size_t source : heard.sources) {
        feeds.emplace_back(Feed{.stage = addSource(set, source)}, set.sources[source].channelInterpretation);
    }

    for (std::size_t graph = 0; graph < set.graphs.size(); ++graph) {
        for (const SoundGraph::Output& output : set.graphs[graph].outputs) {
            if (output.emitter == emitter) {
                feeds.emplace_back(makeFeed(set, graph, output.from), SoundGraph::ChannelInterpretation::Speakers);
            }
        }
    }

    for (const auto& [feed, interpretation] : feeds) {
        channels = heard.positional ? 1 : std::max(channels, countChannels(feed));
    }

    for (const auto& [feed, interpretation] : feeds) {
        outputs.push_back(connect(feed, channels, interpretation));
    }

    sourceStates.resize(sourcePlaces.size());
    parameters.resize(nodePlaces.size());
    double seconds = 0.0;
    for (const SoundGraphNode& processor : processors) {
        seconds += processor.getTail();
    }

    tail = static_cast<std::uint64_t>(seconds * rate);
}

std::size_t SoundGraphRenderer::addSource(const SoundGraphSet& set, std::size_t source) {
    const auto [found, fresh] = sourceStages.try_emplace(source, stages.size());
    if (fresh) {
        readers.emplace_back(set.sources.at(source).sound, rate);
        stages.push_back({.source = sourcePlaces.size(), .channels = readers.back().getChannels()});
        sourcePlaces.push_back(source);
    }

    return found->second;
}

// The stages of what feeds a node come before its own, since no path of a graph comes back to its start.
std::size_t SoundGraphRenderer::addNode(const SoundGraphSet& set, SoundGraphState::NodePlace place) {
    const auto found = nodeStages.find({place.graph, place.node});
    if (found != nodeStages.end()) {
        return found->second;
    }

    const SoundGraph& graph = set.graphs[place.graph];
    const SoundGraph::Node& node = graph.nodes[place.node];
    std::vector<std::pair<Feed, SoundGraph::ChannelInterpretation>> feeds;
    for (const SoundGraph::Connection& connection : graph.connections) {
        if (connection.to.node == place.node) {
            Feed feed = makeFeed(set, place.graph, connection.from);
            feed.input = connection.to.index;
            feeds.emplace_back(feed, node.channelInterpretation);
        }
    }

    for (const SoundGraph::Input& input : graph.inputs) {
        if (input.to.node == place.node) {
            feeds.emplace_back(Feed{.stage = addSource(set, input.source), .input = input.to.index}, set.sources[input.source].channelInterpretation);
        }
    }

    Stage stage{.node = nodePlaces.size()};
    for (const auto& [feed, interpretation] : feeds) {
        const bool merges = node.kind == SoundGraph::Kind::ChannelMerger;
        stage.channels = std::max(stage.channels, merges ? static_cast<std::uint32_t>(feed.input + 1) : countChannels(feed));
    }

    if (node.kind == SoundGraph::Kind::ChannelMixer) {
        stage.channels = node.outputChannels;
    }

    for (const auto& [feed, interpretation] : feeds) {
        if (node.kind != SoundGraph::Kind::ChannelMerger) {
            stage.inputs.push_back(connect(feed, stage.channels, interpretation));
            continue;
        }

        Edge edge = connect(feed, 1, interpretation);
        edge.matrix = ChannelMatrix::intoChannel(edge.matrix, stage.channels, static_cast<std::uint32_t>(feed.input));
        stage.inputs.push_back(std::move(edge));
    }

    oscillates = oscillates || node.kind == SoundGraph::Kind::Oscillator;
    nodePlaces.push_back(place);
    processors.emplace_back(node, rate, stage.channels);
    stages.push_back(std::move(stage));
    nodeStages.emplace(std::pair(place.graph, place.node), stages.size() - 1);
    return stages.size() - 1;
}

SoundGraphRenderer::Feed SoundGraphRenderer::makeFeed(const SoundGraphSet& set, std::size_t graph, SoundGraph::Port port) {
    Feed feed{.stage = addNode(set, {.graph = graph, .node = port.node})};
    if (isSplitter(set.graphs[graph].nodes[port.node])) {
        feed.channel = static_cast<std::uint32_t>(port.index);
    }

    return feed;
}

std::uint32_t SoundGraphRenderer::countChannels(const Feed& feed) const {
    return feed.channel ? 1 : stages[feed.stage].channels;
}

SoundGraphRenderer::Edge SoundGraphRenderer::connect(const Feed& feed, std::uint32_t target, SoundGraph::ChannelInterpretation interpretation) const {
    ChannelMatrix matrix(countChannels(feed), target, interpretation);
    if (feed.channel) {
        matrix = ChannelMatrix::ofChannel(stages[feed.stage].channels, *feed.channel, matrix);
    }

    return {.stage = feed.stage, .matrix = std::move(matrix)};
}

bool SoundGraphRenderer::render(SoundGraphState& state, std::span<float> output) {
    const std::size_t frames = output.size() / channels;
    state.read(sourcePlaces, sourceStates, nodePlaces, parameters);
    bool sounds = oscillates;
    for (Stage& stage : stages) {
        stage.samples.assign(frames * stage.channels, 0.0F);
        if (stage.source) {
            const SoundGraphState::Source& source = sourceStates[*stage.source];
            SoundGraphSource& reader = readers[*stage.source];
            if (reader.render(source, stage.samples)) {
                sounds = true;
                state.report(sourcePlaces[*stage.source], source.generation, reader.getProgress(), reader.isFinished());
                std::ranges::transform(stage.samples, stage.samples.begin(), [gain = source.playback.gain](float sample) { return sample * gain; });
            }

            continue;
        }

        for (const Edge& edge : stage.inputs) {
            edge.matrix.add(stages[edge.stage].samples, stage.samples);
        }

        processors[*stage.node].process(parameters[*stage.node], stage.samples);
    }

    std::ranges::fill(output, 0.0F);
    for (const Edge& edge : outputs) {
        edge.matrix.add(stages[edge.stage].samples, output);
    }

    quiet = sounds ? 0 : quiet + frames;
    return sounds || quiet <= tail;
}

} // namespace haylen::audio
