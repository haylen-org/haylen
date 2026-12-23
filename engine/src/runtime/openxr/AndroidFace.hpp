#pragma once

#include <openxr/openxr.h>

#include <array>

#include "runtime/openxr/Face.hpp"

namespace haylen::platform::openxr {

// The face through `XR_ANDROID_face_tracking`, whose action units of the face have a confidence of the lower half and one of each side of the upper half.
class AndroidFace final : public Face {
  public:
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    AndroidFace(const Instance& instance, XrSession session);
    ~AndroidFace() override;

    AndroidFace(const AndroidFace&) = delete;
    AndroidFace& operator=(const AndroidFace&) = delete;

  protected:
    [[nodiscard]] bool read(XrTime time, Reading& reading) override;

  private:
    PFN_xrCreateFaceTrackerANDROID createTracker = nullptr;
    PFN_xrDestroyFaceTrackerANDROID destroyTracker = nullptr;
    PFN_xrGetFaceStateANDROID getState = nullptr;
    XrFaceTrackerANDROID tracker = XR_NULL_HANDLE;
    std::array<float, XR_FACE_PARAMETER_COUNT_ANDROID> parameters{};
    std::array<float, XR_FACE_REGION_CONFIDENCE_COUNT_ANDROID> confidences{};
};

} // namespace haylen::platform::openxr
