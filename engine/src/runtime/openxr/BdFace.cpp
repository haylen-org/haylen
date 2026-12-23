#include "runtime/openxr/BdFace.hpp"

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/FaceShares.hpp"

namespace haylen::platform::openxr {

bool BdFace::isOffered(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_BD_FACIAL_SIMULATION_EXTENSION_NAME) && instance.readProperties<XrSystemFacialSimulationPropertiesBD>(system, XR_TYPE_SYSTEM_FACIAL_SIMULATION_PROPERTIES_BD).supportsFaceTracking == XR_TRUE;
}

// The default mode reads the cameras alone, since the other modes listen to the voice and need the microphone.
BdFace::BdFace(const Instance& instance, XrSession session) {
    instance.findFunction("xrCreateFaceTrackerBD", createTracker, "find the functions of its face tracking");
    instance.findFunction("xrDestroyFaceTrackerBD", destroyTracker, "find the functions of its face tracking");
    instance.findFunction("xrGetFacialSimulationDataBD", getData, "find the functions of its face tracking");

    const XrFaceTrackerCreateInfoBD info{.type = XR_TYPE_FACE_TRACKER_CREATE_INFO_BD, .next = nullptr, .mode = XR_FACIAL_SIMULATION_MODE_DEFAULT_BD};
    gpu::openxr::Results::check(createTracker(session, &info, &tracker), "track the face");
}

BdFace::~BdFace() {
    if (tracker != XR_NULL_HANDLE) {
        destroyTracker(tracker);
    }
}

bool BdFace::read(XrTime time, Reading& reading) {
    const XrFacialSimulationDataGetInfoBD info{.type = XR_TYPE_FACIAL_SIMULATION_DATA_GET_INFO_BD, .next = nullptr, .time = time};
    XrFacialSimulationDataBD state{};
    state.type = XR_TYPE_FACIAL_SIMULATION_DATA_BD;
    state.faceExpressionWeightCount = static_cast<std::uint32_t>(expressions.size());
    state.faceExpressionWeights = expressions.data();
    gpu::openxr::Results::check(getData(tracker, &info, &state), "read the face");
    if (state.isUpperFaceDataValid == XR_FALSE && state.isLowerFaceDataValid == XR_FALSE) {
        return false;
    }

    FaceShares::add(FaceShares::getSimulation(), expressions, reading.weights);
    reading.upperConfidence = state.isUpperFaceDataValid == XR_TRUE ? 1.0F : 0.0F;
    reading.lowerConfidence = state.isLowerFaceDataValid == XR_TRUE ? 1.0F : 0.0F;
    return true;
}

} // namespace haylen::platform::openxr
