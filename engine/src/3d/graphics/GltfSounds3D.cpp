#include "3d/graphics/GltfSounds3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <span>
#include <utility>

#include "haylen/3d/gltf/GltfAudioSource3D.hpp"
#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/io/MemoryReader.hpp"

namespace haylen::graphics3d {

GltfSounds3D::Result GltfSounds3D::read(const gltf::GltfDocument3D& document, const audio::Decoders& decoders) {
    Result result;
    if (document.audioEmitters.empty() && document.audioGraphs.empty()) {
        return result;
    }

    std::vector<audio::Sound> clips;
    for (std::size_t clip = 0; clip < document.audioClips.size(); ++clip) {
        clips.push_back(readClip(document, decoders, clip, result.notes));
    }

    auto set = std::make_shared<audio::SoundGraphSet>();
    auto sounds = std::make_shared<ModelData3D::Sounds>();
    readSources(document, clips, *sounds, *set);
    readEmitters(document, *sounds, *set);
    readGraphs(document, *sounds, *set, result.notes);
    if (set->emitters.empty()) {
        return result;
    }

    sounds->set = std::move(set);
    result.sounds = std::move(sounds);
    return result;
}

audio::Sound GltfSounds3D::readClip(const gltf::GltfDocument3D& document, const audio::Decoders& decoders, std::size_t clip, std::vector<std::string>& notes) {
    const gltf::GltfAudioClip3D& source = document.audioClips[clip];
    const std::span<const std::uint8_t> bytes = document.getAudioBytes(clip);
    const auto reader = std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(bytes.begin(), bytes.end()));
    try {
        const audio::Sound streamed = audio::Sound::stream(decoders, reader, source.path.empty() ? document.file : source.path);
        const float seconds = streamed.getDuration();
        return seconds > 0.0F && seconds <= kLongestDecoded ? audio::Sound::decode(decoders, reader) : streamed;
    } catch (const std::exception& error) {
        const std::string name = source.path.empty() ? std::format("number {}", clip) : std::format("\"{}\"", source.path);
        notes.push_back(std::format("The model \"{}\" keeps its sound {} silent, since it does not decode: {}", document.file, name, core::ExceptionText::describe(error)));
        constexpr std::array<float, 1> kSilence{0.0F};
        return audio::Sound::fromSamples(kSilence, 1, kSilentRate);
    }
}

// The file counts the priority of a source from 0, the highest one, and the mixer counts up to it.
void GltfSounds3D::readSources(const gltf::GltfDocument3D& document, const std::vector<audio::Sound>& clips, ModelData3D::Sounds& sounds, audio::SoundGraphSet& set) {
    constexpr int kHighest = std::numeric_limits<std::uint8_t>::max();
    for (std::size_t index = 0; index < document.audioSources.size(); ++index) {
        const gltf::GltfAudioSource3D& source = document.audioSources[index];
        const gltf::GltfAudioSource3D::Playback& playback = source.playback;
        const bool taken = std::ranges::find(sounds.sources, source.name, &ModelData3D::Sounds::Source::name) != sounds.sources.end();
        sounds.sources.push_back({.name = source.name.empty() || taken ? std::format("source {}", index) : source.name, .priority = static_cast<std::uint8_t>(kHighest - std::clamp(playback.priority, 0, kHighest))});

        // clang-format off
        set.sources.push_back({
            .sound = clips.at(source.clip),
            .playback = {
                .gain = source.gain,
                .loop = source.loop,
                .loopStart = playback.loopStart,
                .loopEnd = playback.loopEnd,
                .offset = playback.offset,
                .when = playback.when,
                .duration = playback.duration,
                .playbackRate = playback.playbackRate,
            },
            .channelInterpretation = playback.channelInterpretation,
            .playing = source.getState() == gltf::GltfAudioSource3D::State::Playing,
            .paused = source.getState() == gltf::GltfAudioSource3D::State::Paused,
        });
        // clang-format on
    }
}

void GltfSounds3D::readEmitters(const gltf::GltfDocument3D& document, ModelData3D::Sounds& sounds, audio::SoundGraphSet& set) {
    for (const gltf::GltfAudioEmitter3D& emitter : document.audioEmitters) {
        sounds.emitters.push_back({.gain = emitter.gain, .place = emitter.positional ? std::optional(makePlace(*emitter.positional)) : std::nullopt});
        set.emitters.push_back({.sources = emitter.sources, .positional = emitter.positional.has_value()});
    }
}

// The outputs of the graphs that feed an emitter take the place of its own sources.
void GltfSounds3D::readGraphs(const gltf::GltfDocument3D& document, ModelData3D::Sounds& sounds, audio::SoundGraphSet& set, std::vector<std::string>& notes) {
    for (const gltf::GltfAudioGraph3D& source : document.audioGraphs) {
        audio::SoundGraph& graph = set.graphs.emplace_back(source.graph);
        if (!source.problem.empty()) {
            notes.push_back(source.problem);
            continue;
        }

        if (graph.nodes.empty()) {
            continue;
        }

        if (graph.outputs.empty()) {
            sounds.everywhere.push_back(set.emitters.size());
            addOutputs(graph, set.emitters.size());
            sounds.emitters.emplace_back();
            set.emitters.emplace_back();
        }

        for (const audio::SoundGraph::Output& output : graph.outputs) {
            set.emitters[output.emitter].sources.clear();
        }
    }
}

void GltfSounds3D::addOutputs(audio::SoundGraph& graph, std::size_t emitter) {
    for (std::size_t node = 0; node < graph.nodes.size(); ++node) {
        const bool feeds = std::ranges::any_of(graph.connections, [node](const audio::SoundGraph::Connection& connection) { return connection.from.node == node; });
        if (feeds) {
            continue;
        }

        const std::size_t ports = graph.nodes[node].kind == audio::SoundGraph::Kind::ChannelSplitter ? audio::SoundGraph::kMaxChannels : 1;
        for (std::size_t port = 0; port < ports; ++port) {
            graph.outputs.push_back({.from = {.node = node, .index = port}, .emitter = emitter});
        }
    }
}

audio::Emitter GltfSounds3D::makePlace(const gltf::GltfAudioEmitter3D::Positional& positional) noexcept {
    audio::Emitter place{.cone = positional.cone, .falloff = positional.falloff};
    place.cone.outerAngle = std::max(place.cone.outerAngle, place.cone.innerAngle);
    place.cone.outerGain = std::min(place.cone.outerGain, 1.0F);
    const float shortest = std::nextafter(place.falloff->minDistance, std::numeric_limits<float>::infinity());
    place.falloff->maxDistance = std::clamp(place.falloff->maxDistance, shortest, std::numeric_limits<float>::max());
    return place;
}

} // namespace haylen::graphics3d
