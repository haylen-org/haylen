#pragma once

#include "haylen/math/Mat4.hpp"
#include "world/Figure.hpp"
#include "world/Fixture.hpp"
#include "world/Stage.hpp"

namespace marble {

// A mill whose sails turn slowly in the wind of the islands.
class Windmill final : public Fixture {
  public:
    Windmill(Stage& stage, const haylen::math::Mat4& where);

    void step(float seconds) override;
    void update(float seconds, float blend) override;

  private:
    static constexpr float kSpeed = 0.7F;

    Figure figure;
    float turn = 0.0F;
};

} // namespace marble
