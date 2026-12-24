#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/animation/JointLimit3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

class BoneChain3D;
class ModifierPose3D;
class Skeleton3D;

// The limits of the joints of a chain by the names of their bones, which the solvers of inverse kinematics that keep limits share. Each joint turns around the direction toward the next bone of the chain, so its twist is the turn of the bone around its own length.
class ChainLimits3D final {
  public:
    ChainLimits3D() = default;
    explicit ChainLimits3D(std::map<std::string, JointLimit3D, std::less<>> value);

    [[nodiscard]] const std::map<std::string, JointLimit3D, std::less<>>& getLimits() const noexcept {
        return limits;
    }

    // Finds the joints of a bound chain. Throws `std::invalid_argument` for a limit of a bone that is no joint above the tip of the chain.
    void bind(const Skeleton3D& skeleton, const BoneChain3D& chain);

    // Keeps the joint at a place of the chain within its limit, if it has one.
    void clamp(ModifierPose3D& pose, std::size_t index, std::size_t bone) const;

    // Keeps every joint of a bound chain within its limit, from the root down.
    void clamp(ModifierPose3D& pose, const BoneChain3D& chain) const;

    // Reads the key `limits`, an object of joint limits by the names of bones, of a description.
    [[nodiscard]] static ChainLimits3D read(const core::JsonReader& description);

  private:
    // The limit of a joint of the chain with the rest rotation and the axis it turns from.
    struct Joint {
        std::optional<JointLimit3D> limit{};
        math::Quat rest{};
        math::Vec3 axis{};
    };

    std::map<std::string, JointLimit3D, std::less<>> limits;
    std::vector<Joint> joints;
};

} // namespace haylen::animation3d
