#pragma once

#include <cstddef>
#include <memory>

#include "haylen/3d/animation/BoneChain3D.hpp"
#include "haylen/3d/animation/ChainLimits3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `ccd`: inverse kinematics by cyclic coordinate descent over a chain of any length, such as a tail, a tentacle or an arm with its shoulder. Each pass turns every joint from the one above the tip up to the root so the tip points at the target, and keeps each joint within its limit, until the tip lies within the tolerance of the target or the passes run out.
class CcdIk3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        BoneChain3D chain{};
        std::size_t iterations = 10;

        // How close in meters the tip comes to the target before the passes stop.
        float tolerance = 0.001F;

        // The direction in the space of the skeleton that the joints bend toward, such as up for a spine, or zero to keep the bend of the pose.
        math::Vec3 pole{};

        ChainLimits3D limits{};
    };

    // Throws `std::invalid_argument` for no iterations or more than `BoneChain3D::kMaxIterations`, a tolerance that is not a finite number above zero, a pole that is no finite direction and a limit of a bone outside the chain, which `bind` finds.
    explicit CcdIk3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `root`, `tip`, `iterations`, `tolerance`, `pole` and `limits`, an object of limits by the names of bones, of a description.
    [[nodiscard]] static std::shared_ptr<CcdIk3D> read(const core::JsonReader& description);

  private:
    Settings settings;
};

} // namespace haylen::animation3d
