#pragma once

#include <cstdint>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Noise3D.hpp"

namespace haylen::graphics3d {

// Shakes a camera by its trauma, a number from 0 to 1 that hits add and that fades over time, so small hits shake a little and many hits shake hard, through smooth noise that turns and moves the camera by the square of the trauma. A frame applies the shake once after a control placed the camera, so the shake never adds up.
class CameraShake3D final {
  public:
    // The most radians of yaw, pitch and roll and meters of move at a trauma of 1, the trauma that a second takes away, the waves of the noise per second, and the seed of the noise.
    struct Options {
        math::Vec3 maxAngles{0.08F, 0.08F, 0.12F};
        math::Vec3 maxOffset{0.15F, 0.15F, 0.0F};
        float decay = 1.0F;
        float frequency = 18.0F;
        std::uint64_t seed = 1;
    };

    // Throws `std::invalid_argument` for limits that are not finite numbers of 0 or more, or a decay or frequency that is not a finite number of 0 or more.
    explicit CameraShake3D(const Options& options);

    // Adds to the trauma, which stays at most 1. Throws `std::invalid_argument` for an amount that is not finite.
    void addTrauma(float amount);
    [[nodiscard]] float getTrauma() const noexcept {
        return trauma;
    }
    void setTrauma(float value);

    // Moves the time of the shake on, fades the trauma and turns and moves the camera by its shake. The camera holds still with `reducedMotion`, which an app passes while the person asked the system for less motion, and the trauma still fades. Throws `std::invalid_argument` for a time that is not a finite number of 0 or more.
    void apply(Camera3D& camera, float deltaTime, bool reducedMotion);

  private:
    // The waves after which the noise repeats, by which the place in the noise wraps, so a shake moves as finely after days as in its first second.
    static constexpr float kNoisePeriod = 256.0F;

    Options options;
    math::Noise3D noise;
    float trauma = 0.0F;
    float wave = 0.0F;
};

} // namespace haylen::graphics3d
