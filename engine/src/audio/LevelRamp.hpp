#pragma once

#include <cstdint>

namespace haylen::audio {

// A level that the audio thread moves to its target in a straight line, frame by frame, so no change of it leaves a step between two samples.
class LevelRamp final {
  public:
    explicit LevelRamp(float start) noexcept : value(start), target(start) {}

    // Heads for the target from wherever the level is, and reaches it at once without frames.
    void moveTo(float end, std::uint32_t frames) noexcept {
        distance = end - value;
        target = end;
        remaining = frames;
        if (frames == 0) {
            value = end;
            return;
        }

        share = 1.0F / static_cast<float>(frames);
    }

    // Returns the level of the next frame, from its place on the way, so a fade of hours never adds up steps too small for a float.
    [[nodiscard]] float advance() noexcept {
        if (remaining == 0) {
            return value;
        }

        --remaining;
        value = target - distance * (static_cast<float>(remaining) * share);
        return value;
    }

    [[nodiscard]] float getValue() const noexcept {
        return value;
    }
    [[nodiscard]] float getTarget() const noexcept {
        return target;
    }
    [[nodiscard]] bool isMoving() const noexcept {
        return remaining > 0;
    }

  private:
    float value;
    float target;

    // The whole way to the target, and the share of it that each frame takes.
    float distance = 0.0F;
    float share = 0.0F;
    std::uint32_t remaining = 0;
};

} // namespace haylen::audio
