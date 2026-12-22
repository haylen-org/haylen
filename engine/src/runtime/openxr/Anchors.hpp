#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <memory>

#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The anchors that the runtime of a session follows in the world for the app, through the first extension of anchors that the runtime offers for the headset: the spatial entities of `XR_EXT_spatial_anchor` or the anchors of `XR_MSFT_spatial_anchor`. Each anchor publishes where it is in every frame under the number that `add` returned.
class Anchors {
  public:
    Anchors() = default;
    Anchors(const Anchors&) = delete;
    Anchors& operator=(const Anchors&) = delete;
    virtual ~Anchors() = default;

    // The anchors of the first extension that the runtime offers for the headset, or nothing for a runtime without anchors.
    [[nodiscard]] static std::unique_ptr<Anchors> make(const Instance& instance, XrSystemId system, XrSession session);

    // Fixes a pose of the base space to the world, as the base space is at the time that the frame shows. Throws `core::ContractError` with `unsupported` once the runtime refused its anchors, so the engine keeps the anchor itself.
    [[nodiscard]] virtual std::uint64_t add(const haylen::xr::SessionClient::Pose& pose, XrSpace base, XrTime time) = 0;

    // Lets go of an anchor. Throws `core::ContractError` with `invalid` for an anchor that it does not hold.
    virtual void remove(std::uint64_t anchor) = 0;

    // Publishes where each anchor is in the base space at the time that the frame shows, and takes out each anchor that the runtime lost for good.
    virtual void publish(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time) = 0;
};

} // namespace haylen::platform::openxr
