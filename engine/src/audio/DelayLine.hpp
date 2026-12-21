#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace haylen::audio {

// A ring of interleaved frames that the modulated effects read back at fractional delays, on the audio thread once `prepare` sized it on the frame thread.
class DelayLine final {
  public:
    // Holds `frames` frames of the channels, all silent.
    void prepare(std::uint32_t count, std::size_t frames);
    void clear() noexcept;

    // Writes the next frame, which a delay of 0 reads back.
    void write(const float* frame) noexcept;

    // Reads a channel `delay` frames before the newest frame, between two frames by a straight line, for a delay from 0 to the frames it holds less 2.
    [[nodiscard]] float read(std::uint32_t channel, float delay) const noexcept;

    [[nodiscard]] std::size_t getFrames() const noexcept {
        return frames;
    }

  private:
    std::vector<float> ring;
    std::size_t frames = 0;
    std::uint32_t channels = 0;
    std::size_t head = 0;
};

} // namespace haylen::audio
