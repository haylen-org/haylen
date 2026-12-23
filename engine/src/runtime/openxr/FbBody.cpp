#include "runtime/openxr/FbBody.hpp"

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/BodyRest.hpp"

namespace haylen::platform::openxr {

bool FbBody::isOffered(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_FB_BODY_TRACKING_EXTENSION_NAME) && instance.readProperties<XrSystemBodyTrackingPropertiesFB>(system, XR_TYPE_SYSTEM_BODY_TRACKING_PROPERTIES_FB).supportsBodyTracking == XR_TRUE;
}

bool FbBody::hasLegs(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_META_BODY_TRACKING_FULL_BODY_EXTENSION_NAME) && instance.readProperties<XrSystemPropertiesBodyTrackingFullBodyMETA>(system, XR_TYPE_SYSTEM_PROPERTIES_BODY_TRACKING_FULL_BODY_META).supportsFullBodyTracking == XR_TRUE;
}

FbBody::FbBody(const Instance& instance, XrSystemId system, XrSession session) {
    instance.findFunction("xrCreateBodyTrackerFB", createTracker, "find the functions of its body tracking");
    instance.findFunction("xrDestroyBodyTrackerFB", destroyTracker, "find the functions of its body tracking");
    instance.findFunction("xrLocateBodyJointsFB", locateJoints, "find the functions of its body tracking");
    instance.findFunction("xrGetBodySkeletonFB", getSkeleton, "find the functions of its body tracking");

    const bool legs = hasLegs(instance, system);
    const std::size_t count = legs ? static_cast<std::size_t>(XR_FULL_BODY_JOINT_COUNT_META) : static_cast<std::size_t>(XR_BODY_JOINT_COUNT_FB);
    locations.resize(count);
    skeleton.resize(count);

    const XrBodyTrackerCreateInfoFB info{.type = XR_TYPE_BODY_TRACKER_CREATE_INFO_FB, .next = nullptr, .bodyJointSet = legs ? XR_BODY_JOINT_SET_FULL_BODY_META : XR_BODY_JOINT_SET_DEFAULT_FB};
    gpu::openxr::Results::check(createTracker(session, &info, &tracker), "track the body");
}

FbBody::~FbBody() {
    if (tracker != XR_NULL_HANDLE) {
        destroyTracker(tracker);
    }
}

void FbBody::readSkeleton() {
    XrBodySkeletonFB read{.type = XR_TYPE_BODY_SKELETON_FB, .next = nullptr, .jointCount = static_cast<std::uint32_t>(skeleton.size()), .joints = skeleton.data()};
    gpu::openxr::Results::check(getSkeleton(tracker, &read), "read the skeleton of the person");
    rest = BodyRest::read(skeleton);
}

bool FbBody::locate(XrSpace space, XrTime time, Joints& joints) {
    const XrBodyJointsLocateInfoFB info{.type = XR_TYPE_BODY_JOINTS_LOCATE_INFO_FB, .next = nullptr, .baseSpace = space, .time = time};
    XrBodyJointLocationsFB located{.type = XR_TYPE_BODY_JOINT_LOCATIONS_FB, .next = nullptr, .isActive = XR_FALSE, .confidence = 0.0F, .jointCount = static_cast<std::uint32_t>(locations.size()), .jointLocations = locations.data(), .skeletonChangedCount = 0, .time = 0};
    gpu::openxr::Results::check(locateJoints(tracker, &info, &located), "locate the joints of the body");
    if (located.isActive == XR_FALSE) {
        return false;
    }

    if (rest.empty() || located.skeletonChangedCount != skeletonChanges) {
        readSkeleton();
        skeletonChanges = located.skeletonChangedCount;
    }

    for (std::size_t index = 0; index < joints.size(); ++index) {
        const auto place = static_cast<std::size_t>(kJoints[index]);
        if (place >= locations.size()) {
            joints[index] = {};
            continue;
        }

        joints[index] = toJoint(locations[place].locationFlags, locations[place].pose, located.confidence);
        joints[index].location.pose.orientation = (joints[index].location.pose.orientation * rest[place]).getNormalized();
    }

    return true;
}

} // namespace haylen::platform::openxr
