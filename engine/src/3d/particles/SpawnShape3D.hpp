#pragma once

#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// Picks where in the spawn area of an emitter each particle is born and the way it leaves, in the space of the emitter before its own rotation and scale.
class SpawnShape3D final {
  public:
    struct Place {
        math::Vec3 offset{};

        // A direction of length 1.
        math::Vec3 direction{0.0F, 1.0F, 0.0F};
    };

    [[nodiscard]] static Place pick(const EmitterConfig3D& config, math::Random& random);

  private:
    // A point of the area with the way out of it there.
    struct Point {
        math::Vec3 offset{};
        math::Vec3 outward{};
    };

    [[nodiscard]] static Point pickPoint(const EmitterConfig3D& config, math::Random& random);
    [[nodiscard]] static Point pickOnBox(math::Vec3 half, math::Random& random);
    [[nodiscard]] static Place pickCone(const EmitterConfig3D& config, math::Random& random);

    // The way out of the center, at random for the center itself.
    [[nodiscard]] static math::Vec3 getOutward(math::Vec3 offset, math::Random& random);

    // A direction within the spread around another one, which is the whole angle of the cone.
    [[nodiscard]] static math::Vec3 spreadAround(math::Vec3 direction, float spread, math::Random& random);
};

} // namespace haylen::particles3d
