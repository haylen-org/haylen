#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "world/Stage.hpp"

namespace marble {

// The coins of a course, which turn in a wave and draw in one call. A coin that the marble took shrinks away over its place.
class Coins final {
  public:
    Coins(Stage& owner, std::vector<haylen::math::Vec3> where);

    // Takes the coins that the marble reaches and returns where they were.
    [[nodiscard]] const std::vector<haylen::math::Vec3>& take(haylen::math::Vec3 marble);
    void update(float seconds);

    [[nodiscard]] std::size_t getCount() const noexcept {
        return coins.size();
    }

  private:
    static constexpr float kReach = 0.95F;
    static constexpr float kVanish = 0.22F;

    struct Coin {
        haylen::math::Vec3 position;
        bool taken = false;
        float gone = 0.0F;
    };

    Stage& stage;
    std::vector<Coin> coins;
    std::vector<haylen::math::Vec3> reached;
    std::vector<haylen::math::Mat4> transforms;
    haylen::graphics3d::MeshInstance3D copies;
    float time = 0.0F;
};

} // namespace marble
