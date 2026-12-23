#include "audio/SoundGraphState.hpp"

#include <utility>

namespace haylen::audio {

SoundGraphState::SoundGraphState(std::shared_ptr<const SoundGraphSet> value) : set(std::move(value)) {
    for (const SoundGraphSet::Source& source : set->sources) {
        Source state{.playback = source.playback};
        if (source.playing || source.paused) {
            state.status = source.playing ? Status::Playing : Status::Paused;
            state.generation = 1;
        }

        sources.push_back(state);
    }

    for (const SoundGraph& graph : set->graphs) {
        std::vector<Parameters>& nodes = graphs.emplace_back();
        for (const SoundGraph::Node& node : graph.nodes) {
            nodes.push_back({.bypass = node.bypass, .frequency = node.frequency, .detune = node.detune, .qualityFactor = node.qualityFactor, .gain = node.gain, .delayTime = node.delayTime});
        }
    }
}

void SoundGraphState::play(std::size_t source) {
    const std::scoped_lock lock(mutex);
    Source& state = sources.at(source);
    if (state.status != Status::Paused) {
        ++state.generation;
        state.progress = {};
    }

    ++state.plays;
    state.status = Status::Playing;
}

void SoundGraphState::pause(std::size_t source) {
    const std::scoped_lock lock(mutex);
    Source& state = sources.at(source);
    if (state.status == Status::Playing) {
        state.status = Status::Paused;
    }
}

void SoundGraphState::stop(std::size_t source) {
    const std::scoped_lock lock(mutex);
    sources.at(source).status = Status::Stopped;
}

SoundGraphState::Source SoundGraphState::getSource(std::size_t source) const {
    const std::scoped_lock lock(mutex);
    return sources.at(source);
}

void SoundGraphState::setPlayback(std::size_t source, const SoundGraphSet::Playback& value) {
    const std::scoped_lock lock(mutex);
    sources.at(source).playback = value;
}

SoundGraphState::Parameters SoundGraphState::getParameters(NodePlace node) const {
    const std::scoped_lock lock(mutex);
    return graphs.at(node.graph).at(node.node);
}

void SoundGraphState::setParameters(NodePlace node, const Parameters& value) {
    const std::scoped_lock lock(mutex);
    graphs.at(node.graph).at(node.node) = value;
}

void SoundGraphState::read(std::span<const std::size_t> sourcePlaces, std::span<Source> sourceStates, std::span<const NodePlace> nodePlaces, std::span<Parameters> nodeStates) const {
    const std::scoped_lock lock(mutex);
    for (std::size_t index = 0; index < sourcePlaces.size(); ++index) {
        sourceStates[index] = sources[sourcePlaces[index]];
    }

    for (std::size_t index = 0; index < nodePlaces.size(); ++index) {
        nodeStates[index] = graphs[nodePlaces[index].graph][nodePlaces[index].node];
    }
}

// Several emitters may play one source, each through a stream of its own, and the last one that reports tells how far it came.
void SoundGraphState::report(std::size_t source, std::uint64_t generation, const Progress& progress, bool finished) {
    const std::scoped_lock lock(mutex);
    Source& state = sources[source];
    if (state.generation != generation) {
        return;
    }

    state.progress = progress;
    if (finished && state.status == Status::Playing) {
        state.status = Status::Finished;
    }
}

} // namespace haylen::audio
