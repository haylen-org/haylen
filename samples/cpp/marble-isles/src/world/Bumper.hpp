#pragma once

#include "course/CourseData.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "world/Figure.hpp"
#include "world/Fixture.hpp"
#include "world/Stage.hpp"

namespace marble {

// A mushroom that throws the marble back, whose cap gives way and springs up again.
class Bumper final : public Fixture {
  public:
    Bumper(Stage& stage, const CourseData::Place& where);

    void step(float seconds) override;
    void update(float seconds, float blend) override;
    bool touch(const haylen::physics3d::Body3D& other, Marble& marble) override;

  private:
    // The speed that the marble leaves with, in meters per second.
    static constexpr float kThrow = 8.5F;
    static constexpr float kLift = 2.6F;

    CourseData::Place place;
    haylen::physics3d::Body3D body;
    Figure figure;
    float sinceHit = 10.0F;
};

} // namespace marble
