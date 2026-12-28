#pragma once

#include "course/CourseData.hpp"
#include "haylen/math/Vec3.hpp"
#include "world/Figure.hpp"
#include "world/Stage.hpp"

namespace marble {

// Two posts beside the way with a flag, which rises once the marble passed them and marks where it comes back after a fall.
class Checkpoint final {
  public:
    Checkpoint(Stage& stage, const CourseData::Place& where);

    // Raises the flag when the marble is between the posts for the first time, and returns whether it was.
    [[nodiscard]] bool pass(haylen::math::Vec3 marble);
    void update(float seconds);

    [[nodiscard]] const CourseData::Place& getPlace() const noexcept {
        return place;
    }

  private:
    // The meters that the flag climbs.
    static constexpr float kRise = 1.85F;

    CourseData::Place place;
    Figure figure;
    float time = 0.0F;
    float rise = 0.0F;
    bool passed = false;
};

} // namespace marble
