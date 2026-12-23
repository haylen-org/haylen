#pragma once

#include <openxr/openxr.h>

#include <array>

#include "runtime/openxr/Face.hpp"

namespace haylen::platform::openxr {

// The face through `XR_FB_face_tracking2`, which reads the action units of the face from the cameras of the headset with a confidence of each half of the face.
class FbFace final : public Face {
  public:
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    FbFace(const Instance& instance, XrSession session);
    ~FbFace() override;

    FbFace(const FbFace&) = delete;
    FbFace& operator=(const FbFace&) = delete;

  protected:
    [[nodiscard]] bool read(XrTime time, Reading& reading) override;

  private:
    PFN_xrCreateFaceTracker2FB createTracker = nullptr;
    PFN_xrDestroyFaceTracker2FB destroyTracker = nullptr;
    PFN_xrGetFaceExpressionWeights2FB getWeights = nullptr;
    XrFaceTracker2FB tracker = XR_NULL_HANDLE;
    std::array<float, XR_FACE_EXPRESSION2_COUNT_FB> units{};
    std::array<float, XR_FACE_CONFIDENCE2_COUNT_FB> confidences{};
};

} // namespace haylen::platform::openxr
