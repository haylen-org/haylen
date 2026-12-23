#include "runtime/openxr/Face.hpp"

#include <algorithm>

#include "runtime/openxr/AndroidFace.hpp"
#include "runtime/openxr/BdFace.hpp"
#include "runtime/openxr/FbFace.hpp"
#include "runtime/openxr/HtcFace.hpp"

namespace haylen::platform::openxr {

bool Face::isOffered(const Instance& instance, XrSystemId system) {
    return AndroidFace::isOffered(instance, system) || FbFace::isOffered(instance, system) || BdFace::isOffered(instance, system) || HtcFace::isOffered(instance, system);
}

std::unique_ptr<Face> Face::make(const Instance& instance, XrSystemId system, XrSession session) {
    if (AndroidFace::isOffered(instance, system)) {
        return std::make_unique<AndroidFace>(instance, session);
    }

    if (FbFace::isOffered(instance, system)) {
        return std::make_unique<FbFace>(instance, session);
    }

    if (BdFace::isOffered(instance, system)) {
        return std::make_unique<BdFace>(instance, session);
    }

    if (HtcFace::isOffered(instance, system)) {
        return std::make_unique<HtcFace>(instance, system, session);
    }

    return nullptr;
}

// The contract takes weights and confidences from 0 to 1, while several expressions of a runtime may add up past it.
void Face::publish(const haylen::xr::TrackingClient& tracking, const haylen::xr::SessionClient::Location& head, XrTime time) {
    Reading reading;
    if (!read(time, reading)) {
        drop(tracking);
        return;
    }

    for (float& weight : reading.weights) {
        weight = std::clamp(weight, 0.0F, 1.0F);
    }

    tracking.setFace({.location = head, .upperConfidence = std::clamp(reading.upperConfidence, 0.0F, 1.0F), .lowerConfidence = std::clamp(reading.lowerConfidence, 0.0F, 1.0F)}, reading.weights);
    published = true;
}

void Face::drop(const haylen::xr::TrackingClient& tracking) noexcept {
    if (published) {
        tracking.removeFace();
        published = false;
    }
}

} // namespace haylen::platform::openxr
