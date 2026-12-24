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

// The kind `jacobian`: inverse kinematics of a chain of any length by damped least squares, which turns every joint of the chain at once by its share of the step that moves the tip toward the target, so the whole chain bends together, as a spine or a tentacle does. The damping keeps the steps small where the chain lies straight, and each joint stays within its limit.
class JacobianIk3D final : public SkeletonModifier3D {
  public:
    // The smallest damping in meters, below which the steps near a straight chain grow without bound.
    static constexpr float kMinDamping = 0.01F;

    struct Settings {
        BoneChain3D chain{};
        std::size_t iterations = 20;

        // How close in meters the tip comes to the target before the steps stop.
        float tolerance = 0.001F;

        // How much the steps hold back in meters, which trades the speed of the reach for its calm near a straight chain.
        float damping = 0.1F;

        // The direction in the space of the skeleton that the joints bend toward, such as up for a spine, or zero to keep the bend of the pose.
        math::Vec3 pole{};

        ChainLimits3D limits{};
    };

    // Throws `std::invalid_argument` for no iterations or more than `BoneChain3D::kMaxIterations`, a tolerance that is not a finite number above zero, a pole that is no finite direction and a damping below `kMinDamping`.
    explicit JacobianIk3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `root`, `tip`, `iterations`, `tolerance`, `damping`, `pole` and `limits`, an object of limits by the names of bones, of a description.
    [[nodiscard]] static std::shared_ptr<JacobianIk3D> read(const core::JsonReader& description);

  private:
    // One step of damped least squares toward the target.
    void step(ModifierPose3D& pose, math::Vec3 error);

    Settings settings;
};

} // namespace haylen::animation3d
