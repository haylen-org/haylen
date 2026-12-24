#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/3d/animation/BoneChain3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `fabrik`: inverse kinematics of a chain of any length by forward and backward reaching, which moves the joints as points that keep the lengths of the bones, from the tip on the target back to the root in place, and then turns each bone toward the place of the next. It reaches smoothly with few passes and keeps no limits of joints, which `ccd` keeps.
class FabrikIk3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        BoneChain3D chain{};
        std::size_t iterations = 10;

        // How close in meters the tip comes to the target before the passes stop.
        float tolerance = 0.001F;

        // The direction in the space of the skeleton that the joints bend toward, such as up for a spine, or zero to keep the bend of the pose.
        math::Vec3 pole{};
    };

    // Throws `std::invalid_argument` for no iterations or more than `BoneChain3D::kMaxIterations`, a tolerance that is not a finite number above zero and a pole that is no finite direction.
    explicit FabrikIk3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `root`, `tip`, `iterations`, `tolerance` and `pole` of a description.
    [[nodiscard]] static std::shared_ptr<FabrikIk3D> read(const core::JsonReader& description);

  private:
    // Moves the points of the joints toward the target, keeping the lengths between them.
    void reach(math::Vec3 goal);

    // The point at the length from a point toward another.
    [[nodiscard]] static math::Vec3 place(math::Vec3 from, math::Vec3 toward, float length);

    Settings settings;

    // The places of the joints and the lengths between them, which every update reuses.
    std::vector<math::Vec3> points;
    std::vector<float> lengths;
};

} // namespace haylen::animation3d
