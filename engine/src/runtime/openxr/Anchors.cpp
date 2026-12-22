#include "runtime/openxr/Anchors.hpp"

#include "runtime/openxr/EntityAnchors.hpp"
#include "runtime/openxr/SpaceAnchors.hpp"

namespace haylen::platform::openxr {

// The spatial entities of OpenXR are the anchors that every kind of headset shares, so a runtime that offers them keeps the anchors through them.
std::unique_ptr<Anchors> Anchors::make(const Instance& instance, XrSystemId system, XrSession session) {
    if (EntityAnchors::isOffered(instance, system)) {
        return std::make_unique<EntityAnchors>(instance, session);
    }

    if (instance.hasExtension(XR_MSFT_SPATIAL_ANCHOR_EXTENSION_NAME)) {
        return std::make_unique<SpaceAnchors>(instance, session);
    }

    return nullptr;
}

} // namespace haylen::platform::openxr
