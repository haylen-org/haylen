#include "runtime/openxr/AndroidFace.hpp"

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/FaceShares.hpp"

namespace haylen::platform::openxr {

bool AndroidFace::isOffered(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_ANDROID_FACE_TRACKING_EXTENSION_NAME) && instance.readProperties<XrSystemFaceTrackingPropertiesANDROID>(system, XR_TYPE_SYSTEM_FACE_TRACKING_PROPERTIES_ANDROID).supportsFaceTracking == XR_TRUE;
}

AndroidFace::AndroidFace(const Instance& instance, XrSession session) {
    instance.findFunction("xrCreateFaceTrackerANDROID", createTracker, "find the functions of its face tracking");
    instance.findFunction("xrDestroyFaceTrackerANDROID", destroyTracker, "find the functions of its face tracking");
    instance.findFunction("xrGetFaceStateANDROID", getState, "find the functions of its face tracking");

    const XrFaceTrackerCreateInfoANDROID info{.type = XR_TYPE_FACE_TRACKER_CREATE_INFO_ANDROID, .next = nullptr};
    gpu::openxr::Results::check(createTracker(session, &info, &tracker), "track the face");
}

AndroidFace::~AndroidFace() {
    if (tracker != XR_NULL_HANDLE) {
        destroyTracker(tracker);
    }
}

// The service of the system that reads the face starts after the tracker, so a frame before it is ready has no face.
bool AndroidFace::read(XrTime time, Reading& reading) {
    const XrFaceStateGetInfoANDROID info{.type = XR_TYPE_FACE_STATE_GET_INFO_ANDROID, .next = nullptr, .time = time};
    XrFaceStateANDROID state{};
    state.type = XR_TYPE_FACE_STATE_ANDROID;
    state.parametersCapacityInput = static_cast<std::uint32_t>(parameters.size());
    state.parameters = parameters.data();
    state.regionConfidencesCapacityInput = static_cast<std::uint32_t>(confidences.size());
    state.regionConfidences = confidences.data();
    const XrResult result = getState(tracker, &info, &state);
    if (result == XR_ERROR_SERVICE_NOT_READY_ANDROID) {
        return false;
    }

    gpu::openxr::Results::check(result, "read the face");
    if (state.isValid == XR_FALSE || state.faceTrackingState != XR_FACE_TRACKING_STATE_TRACKING_ANDROID) {
        return false;
    }

    FaceShares::add(FaceShares::getActionUnits(), parameters, reading.weights);
    FaceShares::add(FaceShares::getGaze(), parameters, reading.weights);
    reading.weights[static_cast<std::size_t>(haylen::xr::Face::Expression::TongueOut)] = parameters[XR_FACE_PARAMETER_INDICES_TONGUE_OUT_ANDROID];
    reading.upperConfidence = (confidences[XR_FACE_CONFIDENCE_REGIONS_LEFT_UPPER_ANDROID] + confidences[XR_FACE_CONFIDENCE_REGIONS_RIGHT_UPPER_ANDROID]) * 0.5F;
    reading.lowerConfidence = confidences[XR_FACE_CONFIDENCE_REGIONS_LOWER_ANDROID];
    return true;
}

} // namespace haylen::platform::openxr
