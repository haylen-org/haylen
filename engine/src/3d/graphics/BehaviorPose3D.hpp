#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The parts of the bones of a copy of a model that its behavior graph sets, which take the place of what the clips of the animator of the copy give them, while the clips keep every other part.
class BehaviorPose3D final : public animation3d::SkeletonModifier3D {
  public:
    // The parts of the local transform of a bone that the graph set.
    struct Bone {
        std::string name{};
        std::optional<math::Vec3> position{};
        std::optional<math::Quat> rotation{};
        std::optional<math::Vec3> scale{};

        // The place of the bone in the skeleton of the animator, or none while that skeleton lacks it.
        std::optional<std::size_t> place{};
    };

    // The bone of the name, or null before the graph sets a part of it.
    [[nodiscard]] const Bone* find(std::string_view name) const noexcept;

    // The bone of the name in a skeleton, whose parts the caller sets.
    [[nodiscard]] Bone& take(std::string_view name, const animation3d::Skeleton3D& skeleton);

    void bind(const animation3d::Skeleton3D& skeleton) override;
    void apply(animation3d::ModifierPose3D& pose) override;

  private:
    std::vector<Bone> bones;
};

} // namespace haylen::graphics3d
