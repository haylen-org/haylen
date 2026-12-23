#pragma once

#include <openxr/openxr.h>

#include <array>

#include "runtime/openxr/Body.hpp"

namespace haylen::platform::openxr {

// The body through `XR_HTC_body_tracking`, whose 26 joints turn from the same pose of a T as those of the contract, with a confidence of the whole body that is none, low or high.
class HtcBody final : public Body {
  public:
    // The joint of the extension of each joint of the body of the contract, in the order of the contract.
    static constexpr std::array<XrBodyJointHTC, haylen::xr::Body::kJoints> kJoints{
        XR_BODY_JOINT_PELVIS_HTC, XR_BODY_JOINT_SPINE_LOWER_HTC, XR_BODY_JOINT_SPINE_HIGH_HTC, XR_BODY_JOINT_CHEST_HTC, XR_BODY_JOINT_NECK_HTC, XR_BODY_JOINT_HEAD_HTC, XR_BODY_JOINT_LEFT_CLAVICLE_HTC, XR_BODY_JOINT_LEFT_ARM_HTC, XR_BODY_JOINT_LEFT_ELBOW_HTC, XR_BODY_JOINT_LEFT_WRIST_HTC, XR_BODY_JOINT_RIGHT_CLAVICLE_HTC, XR_BODY_JOINT_RIGHT_ARM_HTC, XR_BODY_JOINT_RIGHT_ELBOW_HTC, XR_BODY_JOINT_RIGHT_WRIST_HTC, XR_BODY_JOINT_LEFT_HIP_HTC, XR_BODY_JOINT_LEFT_KNEE_HTC, XR_BODY_JOINT_LEFT_ANKLE_HTC, XR_BODY_JOINT_LEFT_FEET_HTC, XR_BODY_JOINT_RIGHT_HIP_HTC, XR_BODY_JOINT_RIGHT_KNEE_HTC, XR_BODY_JOINT_RIGHT_ANKLE_HTC, XR_BODY_JOINT_RIGHT_FEET_HTC,
    };

    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    HtcBody(const Instance& instance, XrSession session);
    ~HtcBody() override;

    HtcBody(const HtcBody&) = delete;
    HtcBody& operator=(const HtcBody&) = delete;

  protected:
    [[nodiscard]] bool locate(XrSpace space, XrTime time, Joints& joints) override;

  private:
    PFN_xrCreateBodyTrackerHTC createTracker = nullptr;
    PFN_xrDestroyBodyTrackerHTC destroyTracker = nullptr;
    PFN_xrLocateBodyJointsHTC locateJoints = nullptr;
    XrBodyTrackerHTC tracker = XR_NULL_HANDLE;
    std::array<XrBodyJointLocationHTC, XR_BODY_JOINT_COUNT_HTC> locations{};
};

} // namespace haylen::platform::openxr
