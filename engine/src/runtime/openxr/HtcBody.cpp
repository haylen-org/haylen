#include "runtime/openxr/HtcBody.hpp"

#include "gpu/openxr/Results.hpp"

namespace haylen::platform::openxr {

bool HtcBody::isOffered(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_HTC_BODY_TRACKING_EXTENSION_NAME) && instance.readProperties<XrSystemBodyTrackingPropertiesHTC>(system, XR_TYPE_SYSTEM_BODY_TRACKING_PROPERTIES_HTC).supportsBodyTracking == XR_TRUE;
}

HtcBody::HtcBody(const Instance& instance, XrSession session) {
    instance.findFunction("xrCreateBodyTrackerHTC", createTracker, "find the functions of its body tracking");
    instance.findFunction("xrDestroyBodyTrackerHTC", destroyTracker, "find the functions of its body tracking");
    instance.findFunction("xrLocateBodyJointsHTC", locateJoints, "find the functions of its body tracking");

    const XrBodyTrackerCreateInfoHTC info{.type = XR_TYPE_BODY_TRACKER_CREATE_INFO_HTC, .next = nullptr, .bodyJointSet = XR_BODY_JOINT_SET_FULL_HTC};
    gpu::openxr::Results::check(createTracker(session, &info, &tracker), "track the body");
}

HtcBody::~HtcBody() {
    if (tracker != XR_NULL_HANDLE) {
        destroyTracker(tracker);
    }
}

bool HtcBody::locate(XrSpace space, XrTime time, Joints& joints) {
    const XrBodyJointsLocateInfoHTC info{.type = XR_TYPE_BODY_JOINTS_LOCATE_INFO_HTC, .next = nullptr, .baseSpace = space, .time = time};
    XrBodyJointLocationsHTC located{.type = XR_TYPE_BODY_JOINT_LOCATIONS_HTC, .next = nullptr, .combinedLocationFlags = 0, .confidenceLevel = XR_BODY_JOINT_CONFIDENCE_NONE_HTC, .jointLocationCount = XR_BODY_JOINT_COUNT_HTC, .jointLocations = locations.data(), .skeletonGenerationId = 0};
    gpu::openxr::Results::check(locateJoints(tracker, &info, &located), "locate the joints of the body");
    const float confidence = static_cast<float>(located.confidenceLevel) / static_cast<float>(XR_BODY_JOINT_CONFIDENCE_HIGH_HTC);
    for (std::size_t index = 0; index < joints.size(); ++index) {
        const XrBodyJointLocationHTC& location = locations[kJoints[index]];
        joints[index] = toJoint(location.locationFlags, location.pose, confidence);
    }

    return true;
}

} // namespace haylen::platform::openxr
