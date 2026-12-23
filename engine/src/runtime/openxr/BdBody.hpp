#pragma once

#include <openxr/openxr.h>

#include <array>

#include "runtime/openxr/Body.hpp"

namespace haylen::platform::openxr {

// The body through `XR_BD_body_tracking`, whose 24 joints turn from the same pose of a T as those of the contract. The extension does not tell how sure it is of a joint.
class BdBody final : public Body {
  public:
    // The joint of the extension of each joint of the body of the contract, in the order of the contract.
    static constexpr std::array<XrBodyJointBD, haylen::xr::Body::kJoints> kJoints{
        XR_BODY_JOINT_PELVIS_BD, XR_BODY_JOINT_SPINE1_BD, XR_BODY_JOINT_SPINE2_BD, XR_BODY_JOINT_SPINE3_BD, XR_BODY_JOINT_NECK_BD, XR_BODY_JOINT_HEAD_BD, XR_BODY_JOINT_LEFT_COLLAR_BD, XR_BODY_JOINT_LEFT_SHOULDER_BD, XR_BODY_JOINT_LEFT_ELBOW_BD, XR_BODY_JOINT_LEFT_WRIST_BD, XR_BODY_JOINT_RIGHT_COLLAR_BD, XR_BODY_JOINT_RIGHT_SHOULDER_BD, XR_BODY_JOINT_RIGHT_ELBOW_BD, XR_BODY_JOINT_RIGHT_WRIST_BD, XR_BODY_JOINT_LEFT_HIP_BD, XR_BODY_JOINT_LEFT_KNEE_BD, XR_BODY_JOINT_LEFT_ANKLE_BD, XR_BODY_JOINT_LEFT_FOOT_BD, XR_BODY_JOINT_RIGHT_HIP_BD, XR_BODY_JOINT_RIGHT_KNEE_BD, XR_BODY_JOINT_RIGHT_ANKLE_BD, XR_BODY_JOINT_RIGHT_FOOT_BD,
    };

    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    BdBody(const Instance& instance, XrSession session);
    ~BdBody() override;

    BdBody(const BdBody&) = delete;
    BdBody& operator=(const BdBody&) = delete;

  protected:
    [[nodiscard]] bool locate(XrSpace space, XrTime time, Joints& joints) override;

  private:
    PFN_xrCreateBodyTrackerBD createTracker = nullptr;
    PFN_xrDestroyBodyTrackerBD destroyTracker = nullptr;
    PFN_xrLocateBodyJointsBD locateJoints = nullptr;
    XrBodyTrackerBD tracker = XR_NULL_HANDLE;
    std::array<XrBodyJointLocationBD, XR_BODY_JOINT_COUNT_BD> locations{};
};

} // namespace haylen::platform::openxr
