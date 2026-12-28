#pragma once

#include <cstddef>
#include <vector>

#include "haylen/math/Vec3.hpp"

namespace marble {

// The way through a course as points about a meter apart, and the place on it that a marble reached.
class Way final {
  public:
    explicit Way(std::vector<haylen::math::Vec3> line);

    // Moves the place to the point of the way next to the position. It looks only a few meters around the last place, so a way that passes over itself never jumps.
    void follow(haylen::math::Vec3 position);

    // Finds the place among all points again, such as after the marble went back to a checkpoint.
    void find(haylen::math::Vec3 position);

    [[nodiscard]] haylen::math::Vec3 getPoint() const {
        return points[place];
    }

    // The yaw of a view that looks from the place to the point some meters ahead.
    [[nodiscard]] float getYaw(std::size_t ahead) const;

    // The point at a share of the way, from 0 at its start to 1 at its end.
    [[nodiscard]] haylen::math::Vec3 getPointAt(float share) const;

  private:
    // How many points around the last place `follow` looks at.
    static constexpr std::size_t kReach = 6;

    void findBetween(std::size_t first, std::size_t last, haylen::math::Vec3 position);

    std::vector<haylen::math::Vec3> points;
    std::size_t place = 0;
};

} // namespace marble
