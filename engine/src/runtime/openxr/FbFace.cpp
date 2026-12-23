#include "runtime/openxr/FbFace.hpp"

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/FaceShares.hpp"

namespace haylen::platform::openxr {

bool FbFace::isOffered(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_FB_FACE_TRACKING2_EXTENSION_NAME) && instance.readProperties<XrSystemFaceTrackingProperties2FB>(system, XR_TYPE_SYSTEM_FACE_TRACKING_PROPERTIES2_FB).supportsVisualFaceTracking == XR_TRUE;
}

// The face comes from the cameras alone, since a face that the runtime guesses from the voice needs the microphone.
FbFace::FbFace(const Instance& instance, XrSession session) {
    instance.findFunction("xrCreateFaceTracker2FB", createTracker, "find the functions of its face tracking");
    instance.findFunction("xrDestroyFaceTracker2FB", destroyTracker, "find the functions of its face tracking");
    instance.findFunction("xrGetFaceExpressionWeights2FB", getWeights, "find the functions of its face tracking");

    XrFaceTrackingDataSource2FB source = XR_FACE_TRACKING_DATA_SOURCE2_VISUAL_FB;
    const XrFaceTrackerCreateInfo2FB info{.type = XR_TYPE_FACE_TRACKER_CREATE_INFO2_FB, .next = nullptr, .faceExpressionSet = XR_FACE_EXPRESSION_SET2_DEFAULT_FB, .requestedDataSourceCount = 1, .requestedDataSources = &source};
    gpu::openxr::Results::check(createTracker(session, &info, &tracker), "track the face");
}

FbFace::~FbFace() {
    if (tracker != XR_NULL_HANDLE) {
        destroyTracker(tracker);
    }
}

bool FbFace::read(XrTime time, Reading& reading) {
    const XrFaceExpressionInfo2FB info{.type = XR_TYPE_FACE_EXPRESSION_INFO2_FB, .next = nullptr, .time = time};
    XrFaceExpressionWeights2FB state{};
    state.type = XR_TYPE_FACE_EXPRESSION_WEIGHTS2_FB;
    state.weightCount = static_cast<std::uint32_t>(units.size());
    state.weights = units.data();
    state.confidenceCount = static_cast<std::uint32_t>(confidences.size());
    state.confidences = confidences.data();
    gpu::openxr::Results::check(getWeights(tracker, &info, &state), "read the face");
    if (state.isValid == XR_FALSE) {
        return false;
    }

    FaceShares::add(FaceShares::getActionUnits(), units, reading.weights);
    if (state.isEyeFollowingBlendshapesValid == XR_TRUE) {
        FaceShares::add(FaceShares::getGaze(), units, reading.weights);
    }

    reading.weights[static_cast<std::size_t>(haylen::xr::Face::Expression::TongueOut)] = units[XR_FACE_EXPRESSION2_TONGUE_OUT_FB];
    reading.upperConfidence = confidences[XR_FACE_CONFIDENCE2_UPPER_FACE_FB];
    reading.lowerConfidence = confidences[XR_FACE_CONFIDENCE2_LOWER_FACE_FB];
    return true;
}

} // namespace haylen::platform::openxr
