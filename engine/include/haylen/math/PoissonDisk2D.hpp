#pragma once

#include <functional>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

class Random;

// Poisson disk sampling, which spreads random points evenly over an area.
class PoissonDisk2D final {
  public:
    // A distance function makes the spacing vary over the area, such as from a density or noise map. Its results are clamped between the minimum and maximum distances, and two points stay at least the larger of their own distances apart.
    struct Options {
        Rect2D area{};
        float minimumDistance = 64.0F;
        float maximumDistance = 0.0F;
        int attempts = 30;
        std::function<bool(Vec2)> accept{};
        std::function<float(Vec2)> distance{};
    };

    // Returns evenly spread random points where no two points are closer than the minimum distance, and an empty list for an empty area or a minimum distance that is not above 0. The points fill every part of the area that is accepted, also parts far from each other, such as the two banks of a river. Throws `std::invalid_argument` when a distance, an edge of the area or a result of the distance function is not finite, when a distance function comes with a maximum distance below the minimum, when the attempts are not between 1 and 1000, or when the minimum distance is so small for the area that the sampling grid would need more than 16777216 cells.
    [[nodiscard]] static std::vector<Vec2> sample(const Options& options, Random& random);

  private:
    class Grid;

    static constexpr int kMaxAttempts = 1000;

    // A sample places its neighbors from its distance up to this many times it.
    static constexpr float kGrowth = 2.0F;
};

} // namespace haylen::math
