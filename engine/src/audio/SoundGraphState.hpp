#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "audio/SoundGraphSet.hpp"
#include "haylen/audio/SoundGraph.hpp"

namespace haylen::audio {

// What changes while a set of sound graphs plays: the status and the playback of each source and the parameters of each node, which the frame thread writes and the streams of the emitters read before each block, and how far each source came, which the streams write.
class SoundGraphState final {
  public:
    enum class Status : std::uint8_t {
        Stopped,
        Playing,
        Paused,
        Finished,
    };

    // How far a source came since it began: the seconds since then, its wait included, and the frame of its sound that comes next, or none before its first one.
    struct Progress {
        double seconds = 0.0;
        std::optional<std::uint64_t> frame{};
    };

    // A source with the count of the times that it began, so a stream tells a source that began again from one that goes on, and the count of the times that `play` ran, so whoever plays the streams knows that a stream that ended has more to play.
    struct Source {
        SoundGraphSet::Playback playback{};
        Status status = Status::Stopped;
        std::uint64_t generation = 0;
        std::uint64_t plays = 0;
        Progress progress{};
    };

    // The parameters of a node that change, with the meanings that `SoundGraph::Node` gives them.
    struct Parameters {
        bool bypass = false;
        float frequency = 0.0F;
        float detune = 0.0F;
        float qualityFactor = 0.0F;
        float gain = 0.0F;
        float delayTime = 0.0F;
    };

    // The node of a graph by their places in the set.
    struct NodePlace {
        std::size_t graph = 0;
        std::size_t node = 0;

        [[nodiscard]] friend bool operator==(const NodePlace&, const NodePlace&) = default;
    };

    explicit SoundGraphState(std::shared_ptr<const SoundGraphSet> value);

    [[nodiscard]] const SoundGraphSet& getSet() const noexcept {
        return *set;
    }

    // Begins the source from its offset after its wait, or lets it go on when it is paused.
    void play(std::size_t source);
    void pause(std::size_t source);
    void stop(std::size_t source);

    [[nodiscard]] Source getSource(std::size_t source) const;

    // Changes how a source plays, which a source that plays takes at its next block, besides its offset, which it takes the next time that it begins.
    void setPlayback(std::size_t source, const SoundGraphSet::Playback& value);

    [[nodiscard]] Parameters getParameters(NodePlace node) const;
    void setParameters(NodePlace node, const Parameters& value);

    // Copies the sources and the nodes that a stream names into its lists, which hold one entry for each.
    void read(std::span<const std::size_t> sourcePlaces, std::span<Source> sourceStates, std::span<const NodePlace> nodePlaces, std::span<Parameters> nodeStates) const;

    // Keeps how far a source came, unless it began again since, and whether it came to its end.
    void report(std::size_t source, std::uint64_t generation, const Progress& progress, bool finished);

  private:
    std::shared_ptr<const SoundGraphSet> set;
    mutable std::mutex mutex;
    std::vector<Source> sources;
    std::vector<std::vector<Parameters>> graphs;
};

} // namespace haylen::audio
