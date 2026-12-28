#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "world/Stage.hpp"

namespace marble {

// The short effects of a course, each one a system that waits until something bursts at a place.
class Effects final {
  public:
    enum class Kind : std::size_t {
        Coin,
        Dust,
        Bump,
        Checkpoint,
        Finish,
        Return,
    };

    explicit Effects(Stage& stage);

    void play(Kind kind, haylen::math::Vec3 position);
    void update(float seconds);

  private:
    struct Effect {
        const char* file = "";
        std::size_t count = 0;
    };

    // The file and the particles of each effect, in the order of the kinds.
    static constexpr std::array<Effect, 6> kEffects{{{"coin", 14}, {"dust", 12}, {"bump", 18}, {"checkpoint", 36}, {"finish", 90}, {"return", 26}}};

    std::array<std::shared_ptr<haylen::particles3d::ParticleSystem3D>, kEffects.size()> systems;
};

} // namespace marble
