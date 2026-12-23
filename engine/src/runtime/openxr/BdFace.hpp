#pragma once

#include <openxr/openxr.h>

#include <array>

#include "runtime/openxr/Face.hpp"

namespace haylen::platform::openxr {

// The face through `XR_BD_facial_simulation`, whose 52 expressions are those of the contract in an order of its own. The extension tells which half of the face it knows and not how sure it is of it.
class BdFace final : public Face {
  public:
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    BdFace(const Instance& instance, XrSession session);
    ~BdFace() override;

    BdFace(const BdFace&) = delete;
    BdFace& operator=(const BdFace&) = delete;

  protected:
    [[nodiscard]] bool read(XrTime time, Reading& reading) override;

  private:
    PFN_xrCreateFaceTrackerBD createTracker = nullptr;
    PFN_xrDestroyFaceTrackerBD destroyTracker = nullptr;
    PFN_xrGetFacialSimulationDataBD getData = nullptr;
    XrFaceTrackerBD tracker = XR_NULL_HANDLE;
    std::array<float, XR_FACE_EXPRESSION_COUNT_BD> expressions{};
};

} // namespace haylen::platform::openxr
