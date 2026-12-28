#pragma once

#include "course/CourseData.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "world/Figure.hpp"
#include "world/Fixture.hpp"
#include "world/Stage.hpp"

namespace marble {

// A deck that carries the marble over a gap. It waits at each island long enough to roll on and off.
class MovingDeck final : public Fixture {
  public:
    MovingDeck(Stage& owner, const CourseData::Deck& deck);

    void step(float seconds) override;
    void update(float seconds, float blend) override;

  private:
    // The share of its period that the deck stands still, half of it at each end.
    static constexpr float kRest = 0.36F;
    static constexpr float kThickness = 0.3F;

    [[nodiscard]] haylen::math::Vec3 getPlace(float moment) const;

    Stage& stage;
    CourseData::Deck plan;
    haylen::math::Quat rotation;
    haylen::physics3d::Body3D body;
    Figure figure;
    float time = 0.0F;
};

} // namespace marble
