#pragma once

#include <memory>

#include "course/CourseData.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "world/Figure.hpp"
#include "world/Fixture.hpp"
#include "world/Stage.hpp"

namespace marble {

// A pinwheel that blows across the way in gusts, with a calm between them in which the marble passes.
class Fan final : public Fixture {
  public:
    Fan(Stage& stage, const CourseData::Fan& fan);

    void step(float seconds) override;
    void update(float seconds, float blend) override;

  private:
    static constexpr float kGust = 2.4F;
    static constexpr float kCalm = 1.8F;

    [[nodiscard]] bool isBlowing() const noexcept {
        return time < kGust;
    }

    std::unique_ptr<haylen::physics3d::ForceField3D> wind;
    std::shared_ptr<haylen::particles3d::ParticleSystem3D> streaks;
    Figure figure;
    float time = 0.0F;
    float turn = 0.0F;
    float speed = 0.0F;
};

} // namespace marble
