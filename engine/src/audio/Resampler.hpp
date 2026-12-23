#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace haylen::audio {

// Changes the rate of interleaved float sound that arrives in blocks, on any one thread, and keeps between two blocks what the next one needs, so the blocks join without a click.
class Resampler final {
  public:
    // The frames a second that come in and go out.
    struct Rates {
        std::uint32_t input = 0;
        std::uint32_t output = 0;
    };

    Resampler(const Rates& rates, std::uint32_t channelCount);
    ~Resampler();

    Resampler(const Resampler&) = delete;
    Resampler& operator=(const Resampler&) = delete;

    // Adds the block to the end of the samples at the output rate.
    void append(std::span<const float> block, std::vector<float>& samples);

    // Forgets the blocks before, for sound that goes on from another place.
    void reset() noexcept;

  private:
    struct State;

    std::unique_ptr<State> state;
    std::uint32_t channels = 0;
};

} // namespace haylen::audio
