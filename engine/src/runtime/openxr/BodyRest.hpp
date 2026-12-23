#pragma once

#include <openxr/openxr.h>

#include <span>
#include <vector>

#include "haylen/math/Quat.hpp"

namespace haylen::platform::openxr {

// The turns that take the turns of the joints of `XR_FB_body_tracking` into those of the body of the contract, which count from the pose of a T.
class BodyRest final {
  public:
    // Reads the skeleton of the person in the pose of a T, whose arms and head tell where the person looks in it, into the turn that comes before the turn of each joint, by the place of the joint in the skeleton, which holds at least the joints of the upper body. A skeleton without the length that tells it keeps the axes of its space.
    [[nodiscard]] static std::vector<math::Quat> read(std::span<const XrBodySkeletonJointFB> skeleton);
};

} // namespace haylen::platform::openxr
