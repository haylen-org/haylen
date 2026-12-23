#include "runtime/openxr/BodyRest.hpp"

#include "haylen/math/Vec3.hpp"
#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

// The joints of the person in the pose of a T are those of the contract turned by where the person looks in the space of the skeleton.
std::vector<math::Quat> BodyRest::read(std::span<const XrBodySkeletonJointFB> skeleton) {
    const auto place = [skeleton](XrBodyJointFB joint) { return Conversions::toPose(skeleton[static_cast<std::size_t>(joint)].pose).position; };
    const math::Vec3 right = place(XR_BODY_JOINT_RIGHT_ARM_UPPER_FB) - place(XR_BODY_JOINT_LEFT_ARM_UPPER_FB);
    const math::Vec3 up = place(XR_BODY_JOINT_HEAD_FB) - place(XR_BODY_JOINT_HIPS_FB);
    const math::Vec3 forward = math::Vec3::cross(up, right);
    const math::Quat facing = forward.isZero() ? math::Quat{} : math::Quat::lookRotation(forward, up);

    std::vector<math::Quat> rest;
    rest.reserve(skeleton.size());
    for (const XrBodySkeletonJointFB& joint : skeleton) {
        rest.push_back(Conversions::toPose(joint.pose).orientation.getInverse() * facing);
    }

    return rest;
}

} // namespace haylen::platform::openxr
