#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::audio {

// Bends a sound by a curve or by an amount of distortion. With an oversampling of 2 or 4 it bends the sound at that many times its rate, between two filters, so the harmonics that it adds above half the rate do not fold back as noise.
class Waveshaper final {
  public:
    Waveshaper(std::span<const float> shape, float amount, std::uint32_t oversampling, std::uint32_t channelCount);

    void process(std::span<float> samples);

  private:
    // The frames of the sound that a sample of a filter reads.
    static constexpr std::size_t kTaps = 16;

    [[nodiscard]] static std::vector<float> makeFilter(std::uint32_t factor);
    [[nodiscard]] float bend(float sample) const noexcept;
    void bendOversampled(std::span<float> samples, std::uint32_t channel);

    std::vector<float> curve;
    float drive;
    std::uint32_t factor;
    std::uint32_t channels;
    std::vector<float> filter;

    // The samples of each channel that the filters read before those of a block, and room for one channel of a block with them, at the rate of the sound and at the faster one.
    std::vector<std::vector<float>> inputs;
    std::vector<std::vector<float>> bents;
    std::vector<float> input;
    std::vector<float> bent;
};

} // namespace haylen::audio
