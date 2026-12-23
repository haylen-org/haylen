#pragma once

#include <openxr/openxr.h>

#include <array>
#include <memory>

#include "haylen/xr/Face.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The face of the person that the runtime of a session follows, through the first extension of the face that the runtime offers for the headset: `XR_ANDROID_face_tracking`, `XR_FB_face_tracking2`, `XR_BD_facial_simulation` or `XR_HTC_facial_tracking`. In every frame it publishes the weights of the 52 expressions of the contract at the head of the person, and takes the face out while the runtime follows none.
class Face {
  public:
    using Weights = std::array<float, haylen::xr::Face::kExpressions>;

    // What the runtime read of the face in a frame: the weight of each expression and how sure it is of the two halves of the face.
    struct Reading {
        Weights weights{};
        float upperConfidence = 0.0F;
        float lowerConfidence = 0.0F;
    };

    Face(const Face&) = delete;
    Face& operator=(const Face&) = delete;
    virtual ~Face() = default;

    // Whether the runtime offers the face for the headset.
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    // The face of the first extension that the runtime offers for the headset, or nothing for a runtime without one. Throws `std::runtime_error` with a sentence for a runtime that refuses it, such as for an app without the permission that it needs.
    [[nodiscard]] static std::unique_ptr<Face> make(const Instance& instance, XrSystemId system, XrSession session);

    // Publishes the face at the time that the frame shows, at where the head is in the space of the session.
    void publish(const haylen::xr::TrackingClient& tracking, const haylen::xr::SessionClient::Location& head, XrTime time);

    // Takes out the face that it published, such as when the session stops running.
    void drop(const haylen::xr::TrackingClient& tracking) noexcept;

  protected:
    Face() = default;

    // Reads the face at a time into a reading of zeros, or returns false while the runtime follows no face.
    [[nodiscard]] virtual bool read(XrTime time, Reading& reading) = 0;

  private:
    bool published = false;
};

} // namespace haylen::platform::openxr
