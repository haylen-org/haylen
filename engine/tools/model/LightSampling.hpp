#pragma once

#include <array>

#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// The directions and the shares that a bake of light draws its samples by. Every sine and cosine is the one of `math::Math`, so a bake writes the same light on every machine.
class LightSampling final {
  public:
    LightSampling() = delete;

    // Two directions across a direction of length 1 that make a right-handed frame with it.
    [[nodiscard]] static std::array<math::Vec3, 2> getFrame(math::Vec3 direction) noexcept;

    // A direction of the half of space that the normal points into, as often as a surface that faces along the normal gathers light from there. Its density is the cosine to the normal over pi.
    [[nodiscard]] static math::Vec3 scatter(math::Vec3 normal, math::Vec2 numbers) noexcept;

    // A direction of the whole sphere, every one as often.
    [[nodiscard]] static math::Vec3 spread(math::Vec2 numbers) noexcept;

    // A point of a disk of radius 1 around the origin.
    [[nodiscard]] static math::Vec2 fill(math::Vec2 numbers) noexcept;

    [[nodiscard]] static float getLuminance(math::Vec3 light) noexcept;

    // The share of a sample that two ways of drawing it could find, by the density of the one that found it and the density of the other one, whose squares keep the noise of both low.
    [[nodiscard]] static float weigh(float density, float other) noexcept;

    // The point beside a surface that a ray leaves from along the normal, far enough that the ray misses the surface it starts on at any distance from the origin.
    [[nodiscard]] static math::Vec3 lift(math::Vec3 point, math::Vec3 normal) noexcept;
};

} // namespace haylen::tools::model
