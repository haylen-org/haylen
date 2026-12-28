#pragma once

#include "course/CourseData.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "world/Figure.hpp"
#include "world/Stage.hpp"

namespace marble {

// The arch at the end of a course with a disc of turning light, which flares as the marble rolls through it.
class Gate final {
  public:
    Gate(Stage& stage, const CourseData::Place& where);

    [[nodiscard]] bool holds(haylen::math::Vec3 marble) const;
    void flare();
    void update(float seconds);

    // The middle of the light, which the marble flies into.
    [[nodiscard]] haylen::math::Vec3 getCenter() const;

  private:
    static constexpr float kRadius = 1.62F;

    void shine(float strength);

    CourseData::Place place;
    Figure figure;
    haylen::graphics3d::Material3D light;
    float flash = 0.0F;
};

} // namespace marble
