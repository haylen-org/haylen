#pragma once

#include <openxr/openxr.h>

#include <array>
#include <memory>
#include <vector>

#include "haylen/xr/Body.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The body of the person that the runtime of a session follows, through the first extension of the body that the runtime offers for the headset: `XR_FB_body_tracking`, with the legs of `XR_META_body_tracking_full_body` where it has them, `XR_BD_body_tracking` or `XR_HTC_body_tracking`. In every frame it publishes the 22 joints of the body of the contract, and takes the body out while the runtime follows none.
class Body {
  public:
    using Joints = std::array<haylen::xr::TrackingClient::BodyJoint, haylen::xr::Body::kJoints>;

    Body(const Body&) = delete;
    Body& operator=(const Body&) = delete;
    virtual ~Body() = default;

    // Whether the runtime offers the body for the headset.
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    // The body of the first extension that the runtime offers for the headset, or nothing for a runtime without one. Throws `std::runtime_error` with a sentence for a runtime that refuses it, such as for an app without the permission that it needs.
    [[nodiscard]] static std::unique_ptr<Body> make(const Instance& instance, XrSystemId system, XrSession session);

    // Publishes the body at the time that the frame shows, in the space of the session.
    void publish(const haylen::xr::TrackingClient& tracking, XrSpace space, XrTime time);

    // Takes out the body that it published, such as when the session stops running.
    void drop(const haylen::xr::TrackingClient& tracking) noexcept;

  protected:
    Body() = default;

    // Reads the joints at a time in a space, or returns false while the runtime follows no body.
    [[nodiscard]] virtual bool locate(XrSpace space, XrTime time, Joints& joints) = 0;

    // A joint from its location and how sure the runtime is of the body, untracked where the runtime does not know it, and with no confidence where the runtime guesses it from the rest of the body.
    [[nodiscard]] static haylen::xr::TrackingClient::BodyJoint toJoint(XrSpaceLocationFlags flags, const XrPosef& pose, float confidence) noexcept;

  private:
    bool published = false;
    Joints located{};
    std::vector<HaylenXrTrackingBodyJoint> sent;
};

} // namespace haylen::platform::openxr
