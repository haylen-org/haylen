#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstdint>
#include <vector>

#include "haylen/math/Quat.hpp"
#include "runtime/openxr/Body.hpp"

namespace haylen::platform::openxr {

// The body through `XR_FB_body_tracking`, whose joints cover the upper body, and through `XR_META_body_tracking_full_body` the legs too where the runtime has them. The joints of the extension have axes of their own, so their turns count from the skeleton of the person in the pose of a T, which the runtime hands out and changes as it measures the person. The confidence is that of the whole body.
class FbBody final : public Body {
  public:
    // The joint of the full body of the extension of each joint of the body of the contract, in the order of the contract, whose joints before the legs are those of the upper body too.
    static constexpr std::array<XrFullBodyJointMETA, haylen::xr::Body::kJoints> kJoints{
        XR_FULL_BODY_JOINT_HIPS_META, XR_FULL_BODY_JOINT_SPINE_LOWER_META, XR_FULL_BODY_JOINT_SPINE_UPPER_META, XR_FULL_BODY_JOINT_CHEST_META, XR_FULL_BODY_JOINT_NECK_META, XR_FULL_BODY_JOINT_HEAD_META, XR_FULL_BODY_JOINT_LEFT_SHOULDER_META, XR_FULL_BODY_JOINT_LEFT_ARM_UPPER_META, XR_FULL_BODY_JOINT_LEFT_ARM_LOWER_META, XR_FULL_BODY_JOINT_LEFT_HAND_WRIST_META, XR_FULL_BODY_JOINT_RIGHT_SHOULDER_META, XR_FULL_BODY_JOINT_RIGHT_ARM_UPPER_META, XR_FULL_BODY_JOINT_RIGHT_ARM_LOWER_META, XR_FULL_BODY_JOINT_RIGHT_HAND_WRIST_META, XR_FULL_BODY_JOINT_LEFT_UPPER_LEG_META, XR_FULL_BODY_JOINT_LEFT_LOWER_LEG_META, XR_FULL_BODY_JOINT_LEFT_FOOT_ANKLE_META, XR_FULL_BODY_JOINT_LEFT_FOOT_BALL_META, XR_FULL_BODY_JOINT_RIGHT_UPPER_LEG_META, XR_FULL_BODY_JOINT_RIGHT_LOWER_LEG_META, XR_FULL_BODY_JOINT_RIGHT_FOOT_ANKLE_META, XR_FULL_BODY_JOINT_RIGHT_FOOT_BALL_META,
    };

    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    FbBody(const Instance& instance, XrSystemId system, XrSession session);
    ~FbBody() override;

    FbBody(const FbBody&) = delete;
    FbBody& operator=(const FbBody&) = delete;

  protected:
    [[nodiscard]] bool locate(XrSpace space, XrTime time, Joints& joints) override;

  private:
    // Whether the runtime follows the legs of the person who wears the headset.
    [[nodiscard]] static bool hasLegs(const Instance& instance, XrSystemId system);
    void readSkeleton();

    PFN_xrCreateBodyTrackerFB createTracker = nullptr;
    PFN_xrDestroyBodyTrackerFB destroyTracker = nullptr;
    PFN_xrLocateBodyJointsFB locateJoints = nullptr;
    PFN_xrGetBodySkeletonFB getSkeleton = nullptr;
    XrBodyTrackerFB tracker = XR_NULL_HANDLE;
    std::vector<XrBodyJointLocationFB> locations;
    std::vector<XrBodySkeletonJointFB> skeleton;
    std::uint32_t skeletonChanges = 0;
    std::vector<math::Quat> rest;
};

} // namespace haylen::platform::openxr
