#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/audio/Sound.hpp"
#include "haylen/audio/SoundGraph.hpp"

namespace haylen::audio {

// The sources, the emitters and the graphs between them that sound together, such as those of a glTF file. Nothing changes a set, so every copy of what sounds shares one and keeps what changes in a `SoundGraphState` of its own.
struct SoundGraphSet {
    // How a source plays its sound: its gain, whether it starts again at the end of its loop, the loop in seconds, which spans the whole sound unless its end lies past its start, the second of the sound that it begins at, the seconds that it waits before, the seconds that it plays at most, how fast it reads the sound, and how it changes its count of channels.
    struct Playback {
        float gain = 1.0F;
        bool loop = false;
        float loopStart = 0.0F;
        float loopEnd = 0.0F;
        float offset = 0.0F;
        float when = 0.0F;
        std::optional<float> duration{};
        float playbackRate = 1.0F;
    };

    struct Source {
        Sound sound{};
        Playback playback{};
        SoundGraph::ChannelInterpretation channelInterpretation = SoundGraph::ChannelInterpretation::Speakers;

        // Whether it plays or waits paused from the start.
        bool playing = false;
        bool paused = false;
    };

    // The sources that feed an emitter without a graph, which an emitter that a graph feeds has none of, and whether it has a place, which makes its sound mono.
    struct Emitter {
        std::vector<std::size_t> sources{};
        bool positional = false;
    };

    std::vector<Source> sources{};
    std::vector<Emitter> emitters{};
    std::vector<SoundGraph> graphs{};
};

} // namespace haylen::audio
