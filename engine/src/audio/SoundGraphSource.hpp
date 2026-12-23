#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "audio/SoundGraphSet.hpp"
#include "audio/SoundGraphState.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Sound.hpp"

namespace haylen::audio {

// Reads the sound of one source for one stream of a set of graphs, at the rate of the stream and the speed of the source, with its wait, its loop and its duration. A stream that starts in the middle of a source goes on from where the state says that it came to.
class SoundGraphSource final {
  public:
    // The fastest that a source reads its sound, which bounds the work of a block, and the shortest loop in seconds, which bounds how often a block starts it again.
    static constexpr float kFastestPlayback = 16.0F;
    static constexpr double kShortestLoop = 0.01;

    SoundGraphSource(const Sound& value, std::uint32_t streamRate);

    [[nodiscard]] std::uint32_t getChannels() const noexcept {
        return channels;
    }

    // Writes the next frames, silence where the source does not sound, and returns whether it plays or waits to.
    bool render(const SoundGraphState::Source& state, std::span<float> output);

    // How far the source came, and whether it came to its end.
    [[nodiscard]] SoundGraphState::Progress getProgress() const;
    [[nodiscard]] bool isFinished() const noexcept {
        return finished;
    }

  private:
    // The frames that a cubic curve goes through, of which the second and the third hold the place that sounds between them.
    static constexpr std::size_t kHistory = 4;
    static constexpr std::size_t kAhead = 3;
    static constexpr std::size_t kChunkFrames = 512;

    // The longest wait, offset or duration, about eleven days, whose frames always fit.
    static constexpr double kLongestSeconds = 1.0e6;

    [[nodiscard]] static std::uint64_t toFrames(double seconds, std::uint32_t frameRate) noexcept;

    void begin(const SoundGraphState::Source& state);
    void fetch(const SoundGraphSet::Playback& playback);
    void refill(const SoundGraphSet::Playback& playback);
    void moveTo(std::uint64_t frame);
    void writeFrame(std::span<float> output) const;

    Sound sound;
    std::uint32_t rate;
    std::uint32_t channels;
    std::unique_ptr<Decoder::Stream> stream;
    std::uint64_t generation = 0;
    std::uint64_t elapsed = 0;
    bool primed = false;
    bool finished = false;

    // The frames that the stream decoded and the source has not taken, the place in the sound of the frame after them, and whether the sound ended.
    std::vector<float> chunk;
    std::size_t taken = 0;
    std::size_t decoded = 0;
    std::uint64_t position = 0;
    bool ended = false;

    // The last frames taken, one after the other, with the count of those past the end of the sound, and the place between the second and the third.
    std::array<std::array<float, SoundGraph::kMaxChannels>, kHistory> history{};
    std::size_t padding = 0;
    double fraction = 0.0;
};

} // namespace haylen::audio
