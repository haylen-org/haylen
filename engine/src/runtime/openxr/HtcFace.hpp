#pragma once

#include <openxr/openxr.h>

#include <array>
#include <span>

#include "runtime/openxr/Face.hpp"

namespace haylen::platform::openxr {

// The face through `XR_HTC_facial_tracking`, whose eyes and lips come from cameras of their own, so a headset may follow one half of the face alone. The extension does not tell how sure it is of a half that it follows.
class HtcFace final : public Face {
  public:
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    HtcFace(const Instance& instance, XrSystemId system, XrSession session);
    ~HtcFace() override;

    HtcFace(const HtcFace&) = delete;
    HtcFace& operator=(const HtcFace&) = delete;

  protected:
    [[nodiscard]] bool read(XrTime time, Reading& reading) override;

  private:
    void destroy() noexcept;

    // Reads the expressions of the eyes or of the lips, or returns false while the headset does not follow them.
    [[nodiscard]] bool readHalf(XrFacialTrackerHTC tracker, XrTime time, std::span<float> weights) const;

    PFN_xrCreateFacialTrackerHTC createTracker = nullptr;
    PFN_xrDestroyFacialTrackerHTC destroyTracker = nullptr;
    PFN_xrGetFacialExpressionsHTC getExpressions = nullptr;
    XrFacialTrackerHTC eyeTracker = XR_NULL_HANDLE;
    XrFacialTrackerHTC lipTracker = XR_NULL_HANDLE;
    std::array<float, XR_FACIAL_EXPRESSION_EYE_COUNT_HTC> eyes{};
    std::array<float, XR_FACIAL_EXPRESSION_LIP_COUNT_HTC> lips{};
};

} // namespace haylen::platform::openxr
