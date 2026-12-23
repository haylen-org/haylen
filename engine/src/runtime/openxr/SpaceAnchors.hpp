#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <vector>

#include "runtime/openxr/Anchors.hpp"
#include "runtime/openxr/Handle.hpp"

namespace haylen::platform::openxr {

// The anchors of `XR_MSFT_spatial_anchor`, each with a space of its own that the session locates in every frame.
class SpaceAnchors final : public Anchors {
  public:
    SpaceAnchors(const Instance& instance, XrSession owner);
    ~SpaceAnchors() override;

    SpaceAnchors(const SpaceAnchors&) = delete;
    SpaceAnchors& operator=(const SpaceAnchors&) = delete;

    [[nodiscard]] std::uint64_t add(const haylen::xr::SessionClient::Pose& pose, XrSpace base, XrTime time) override;
    void remove(std::uint64_t anchor) override;
    void publish(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time) override;

  private:
    // One anchor of the runtime with its space and where it was last.
    struct Entry {
        std::uint64_t id = 0;
        XrSpatialAnchorMSFT anchor = XR_NULL_HANDLE;
        Handle<XrSpace, &xrDestroySpace> space{};
        haylen::xr::SessionClient::Location location;
    };

    XrSession session;
    PFN_xrCreateSpatialAnchorMSFT createAnchor = nullptr;
    PFN_xrCreateSpatialAnchorSpaceMSFT createSpace = nullptr;
    PFN_xrDestroySpatialAnchorMSFT destroyAnchor = nullptr;
    std::vector<Entry> entries;
    std::uint64_t nextAnchor = 1;
};

} // namespace haylen::platform::openxr
