#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include "haylen/audio/Effect.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// Bends the wave so loud parts flatten, which adds the harmonics of an overdriven amplifier. The drive in decibels, from 0 to 48, lifts the input into the curve, the shape `Soft` rounds the peaks with a hyperbolic tangent and `Hard` cuts them flat at full scale, and the result mixes at the wet level over the input at the dry level.
class Distortion final : public Effect {
  public:
    enum class Shape : std::uint8_t {
        Soft,
        Hard,
    };

    struct Settings {
        Shape shape = Shape::Soft;
        float drive = 12.0F;
        float wet = 1.0F;
        float dry = 0.0F;
    };

    explicit Distortion(const Settings& settings);

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<Distortion>& type);

    [[nodiscard]] Shape getShape() const noexcept {
        return shape.load(std::memory_order_relaxed);
    }
    void setShape(Shape value) noexcept {
        shape.store(value, std::memory_order_relaxed);
    }
    [[nodiscard]] float getDrive() const noexcept {
        return drive.load(std::memory_order_relaxed);
    }
    void setDrive(float value);
    [[nodiscard]] float getWet() const noexcept {
        return wet.load(std::memory_order_relaxed);
    }
    void setWet(float value);
    [[nodiscard]] float getDry() const noexcept {
        return dry.load(std::memory_order_relaxed);
    }
    void setDry(float value);

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<Shape> shape{Shape::Soft};
    std::atomic<float> drive{0.0F};
    std::atomic<float> wet{0.0F};
    std::atomic<float> dry{0.0F};

    // Audio thread state: the channels of the mixer.
    std::uint32_t channels = 0;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<audio::Distortion::Shape> : EnumTable<audio::Distortion::Shape> {
    static constexpr std::array<Entry, 2> kNames{{{"soft", Value::Soft}, {"hard", Value::Hard}}};
};

} // namespace haylen::core
