#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Effect.hpp"

namespace haylen::audio {

// Places a voice among the speakers of a surround layout. A placed voice plays its channels mixed down to one through the speakers around its azimuth, and a voice that is not placed keeps its channels, while both send a share of that mix to the low-frequency channel and pass the low-frequency channel of their sound. The frame thread sets where the voice plays, and the audio thread glides there over its next block, so a voice that moves never clicks.
class SpeakerPanner final : public Effect {
  public:
    SpeakerPanner(const ChannelLayout& value, std::uint32_t sourceChannels);

    // Places the voice at the azimuth with the spread, or keeps its channels without an azimuth, and sends the share of its mix to the low-frequency channel.
    void place(std::optional<float> azimuth, float spread, float lowFrequencySend);

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    void prepare(std::uint32_t sampleRate, std::uint32_t channels) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    ChannelLayout layout;
    std::optional<std::size_t> lowFrequency;

    // The weight of each channel in the mix down to one, which keeps a sound as loud as the channels it fills.
    float downmix = 0.5F;
    std::vector<float> point;

    // What each channel plays of its own input and of the mix down to one, as the frame thread asks and as the audio thread plays it now.
    std::unique_ptr<std::atomic<float>[]> dryTargets;
    std::unique_ptr<std::atomic<float>[]> wetTargets;
    std::vector<float> dry;
    std::vector<float> wet;
    std::vector<float> dryStep;
    std::vector<float> wetStep;
};

} // namespace haylen::audio
