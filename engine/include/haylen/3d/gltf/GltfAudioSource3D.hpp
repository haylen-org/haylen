#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// A source of `KHR_audio_emitter`, which plays a sound of the document for the emitters and the audio graphs that name it.
struct GltfAudioSource3D {
    enum class State : std::uint8_t {
        Playing,
        Paused,
        Stopped,
    };

    // How `KHR_audio_graph` plays the source: the loop in seconds, which spans the whole sound unless its end lies past its start, the second of the sound that it begins at, the seconds that it waits before, the longest that it plays, the speed that it reads the sound at, its priority from 0, the highest, to 256, the state that it starts in, which takes the place of `autoPlay`, and how it changes its count of channels.
    struct Playback {
        float loopStart = 0.0F;
        float loopEnd = 0.0F;
        float offset = 0.0F;
        float when = 0.0F;
        std::optional<float> duration{};
        float playbackRate = 1.0F;
        int priority = 128;
        std::optional<State> state{};
        audio::SoundGraph::ChannelInterpretation channelInterpretation = audio::SoundGraph::ChannelInterpretation::Speakers;

        [[nodiscard]] friend bool operator==(const Playback&, const Playback&) = default;
    };

    std::string name{};
    std::size_t clip = 0;
    float gain = 1.0F;
    bool loop = false;
    bool autoPlay = false;
    Playback playback{};
    core::Json extras{};
    core::Json extensions{};

    // The state that the source starts in.
    [[nodiscard]] State getState() const noexcept {
        return playback.state.value_or(autoPlay ? State::Playing : State::Stopped);
    }
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfAudioSource3D::State> : EnumTable<haylen::gltf::GltfAudioSource3D::State> {
    static constexpr std::array<Entry, 3> kNames{{{"playing", Value::Playing}, {"paused", Value::Paused}, {"stopped", Value::Stopped}}};
};

} // namespace haylen::core
