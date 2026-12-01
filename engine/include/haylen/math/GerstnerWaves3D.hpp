#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {

// The waves of a surface of water as a sum of Gerstner waves in meters and seconds, which move the water in circles, so their crests turn sharp and their troughs flat, as the waves of the sea do. The surface rests at a height of zero on the plane `x`, `z`, and each wave travels along its direction at the speed that deep water gives its length. The physics floats bodies on these waves, and a renderer that draws them evaluates the same sums at the same time, so what floats stays on the water that shows.
class GerstnerWaves3D final {
  public:
    // A wave travels along `direction` on the plane `x`, `z`, with crests `wavelength` meters apart and `amplitude` meters above the rest height. Its steepness from 0 to 1 sharpens the crests, where 1 is the sharpest that the waves take together without folding over, and its phase in radians offsets it.
    struct Wave {
        Vec2 direction{1.0F, 0.0F};
        float wavelength = 10.0F;
        float amplitude = 0.25F;
        float steepness = 0.5F;
        float phase = 0.0F;
    };

    // The water at a point of the plane: the height of its surface, the normal of the surface and the velocity of the water there.
    struct Sample {
        float height = 0.0F;
        Vec3 normal{0.0F, 1.0F, 0.0F};
        Vec3 velocity{};
    };

    // The most waves of a surface.
    static constexpr std::size_t kMaxWaves = 64;

    GerstnerWaves3D() = default;

    // Throws `std::invalid_argument` with a sentence that says what a wave takes, for more than `kMaxWaves` waves, a direction that is zero or not finite, a wavelength that is not above zero, an amplitude below zero, a steepness outside 0 to 1 and values that are not finite.
    explicit GerstnerWaves3D(std::vector<Wave> list);

    [[nodiscard]] std::span<const Wave> getWaves() const noexcept {
        return waves;
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return waves.empty();
    }

    // The highest the surface rises above its rest height, the sum of the amplitudes.
    [[nodiscard]] float getMaxHeight() const noexcept {
        return maxHeight;
    }

    // Where the water that rests at the point of the plane is at the time, moved along and across the plane and up.
    [[nodiscard]] Vec3 getDisplacement(Vec2 point, float time) const noexcept;

    // The surface above the point of the plane at the time, found by following the water back to where it rests, within a millimeter for waves that do not fold over. Allocates nothing.
    [[nodiscard]] Sample sample(Vec2 point, float time) const noexcept;

  private:
    // The passes that find the water that moved over a point of the plane.
    static constexpr int kInversePasses = 6;

    struct Constants {
        Vec2 direction{};
        float number = 0.0F;
        float frequency = 0.0F;
        float sharpness = 0.0F;
    };

    [[nodiscard]] float angleOf(std::size_t index, Vec2 point, float time) const noexcept;

    std::vector<Wave> waves;
    std::vector<Constants> constants;
    float maxHeight = 0.0F;
};

} // namespace haylen::math
