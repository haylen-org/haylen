#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

class Skeleton3D;

// The rest pose of a skeleton in the space of the skeleton, which the modifiers that follow a tracked person compare with the pose of the person while they bind. It lasts no longer than the skeleton.
class SkeletonRest3D final {
  public:
    explicit SkeletonRest3D(const Skeleton3D& rested);

    [[nodiscard]] const math::Transform3D& getModelTransform(std::size_t bone) const {
        return models.at(bone);
    }

    // The way from a bone to the first bone under it, or none for a bone without one away from it.
    [[nodiscard]] std::optional<math::Vec3> findForward(std::size_t bone) const;

  private:
    const Skeleton3D& skeleton;
    std::vector<math::Transform3D> models;
};

} // namespace haylen::animation3d
