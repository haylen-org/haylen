#include "runtime/openxr/HtcFace.hpp"

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/FaceShares.hpp"

namespace haylen::platform::openxr {

bool HtcFace::isOffered(const Instance& instance, XrSystemId system) {
    if (!instance.hasExtension(XR_HTC_FACIAL_TRACKING_EXTENSION_NAME)) {
        return false;
    }

    const auto properties = instance.readProperties<XrSystemFacialTrackingPropertiesHTC>(system, XR_TYPE_SYSTEM_FACIAL_TRACKING_PROPERTIES_HTC);
    return properties.supportEyeFacialTracking == XR_TRUE || properties.supportLipFacialTracking == XR_TRUE;
}

HtcFace::HtcFace(const Instance& instance, XrSystemId system, XrSession session) {
    instance.findFunction("xrCreateFacialTrackerHTC", createTracker, "find the functions of its face tracking");
    instance.findFunction("xrDestroyFacialTrackerHTC", destroyTracker, "find the functions of its face tracking");
    instance.findFunction("xrGetFacialExpressionsHTC", getExpressions, "find the functions of its face tracking");

    const auto properties = instance.readProperties<XrSystemFacialTrackingPropertiesHTC>(system, XR_TYPE_SYSTEM_FACIAL_TRACKING_PROPERTIES_HTC);
    if (properties.supportEyeFacialTracking == XR_TRUE) {
        const XrFacialTrackerCreateInfoHTC info{.type = XR_TYPE_FACIAL_TRACKER_CREATE_INFO_HTC, .next = nullptr, .facialTrackingType = XR_FACIAL_TRACKING_TYPE_EYE_DEFAULT_HTC};
        gpu::openxr::Results::check(createTracker(session, &info, &eyeTracker), "track the eyes of the face");
    }

    if (properties.supportLipFacialTracking == XR_TRUE) {
        const XrFacialTrackerCreateInfoHTC info{.type = XR_TYPE_FACIAL_TRACKER_CREATE_INFO_HTC, .next = nullptr, .facialTrackingType = XR_FACIAL_TRACKING_TYPE_LIP_DEFAULT_HTC};
        const XrResult result = createTracker(session, &info, &lipTracker);
        if (XR_FAILED(result)) {
            destroy();
        }

        gpu::openxr::Results::check(result, "track the lips of the face");
    }
}

HtcFace::~HtcFace() {
    destroy();
}

void HtcFace::destroy() noexcept {
    for (XrFacialTrackerHTC tracker : {eyeTracker, lipTracker}) {
        if (tracker != XR_NULL_HANDLE) {
            destroyTracker(tracker);
        }
    }

    eyeTracker = XR_NULL_HANDLE;
    lipTracker = XR_NULL_HANDLE;
}

bool HtcFace::readHalf(XrFacialTrackerHTC tracker, XrTime time, std::span<float> weights) const {
    if (tracker == XR_NULL_HANDLE) {
        return false;
    }

    XrFacialExpressionsHTC state{.type = XR_TYPE_FACIAL_EXPRESSIONS_HTC, .next = nullptr, .isActive = XR_FALSE, .sampleTime = time, .expressionCount = static_cast<std::uint32_t>(weights.size()), .expressionWeightings = weights.data()};
    gpu::openxr::Results::check(getExpressions(tracker, &state), "read the face");
    return state.isActive == XR_TRUE;
}

bool HtcFace::read(XrTime time, Reading& reading) {
    const bool upper = readHalf(eyeTracker, time, eyes);
    if (upper) {
        FaceShares::add(FaceShares::getEyes(), eyes, reading.weights);
    }

    const bool lower = readHalf(lipTracker, time, lips);
    if (lower) {
        FaceShares::add(FaceShares::getLips(), lips, reading.weights);
    }

    reading.upperConfidence = upper ? 1.0F : 0.0F;
    reading.lowerConfidence = lower ? 1.0F : 0.0F;
    return upper || lower;
}

} // namespace haylen::platform::openxr
