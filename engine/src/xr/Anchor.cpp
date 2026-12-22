#include "haylen/xr/Anchor.hpp"

#include <stdexcept>

#include "haylen/xr/Session.hpp"

namespace haylen::xr {

void Anchor::remove() {
    if (!addedByApp) {
        throw std::logic_error("The anchor comes from the runtime of XR or an extension of a plugin, which takes it out itself.");
    }

    if (session != nullptr) {
        session->removeAnchor(*this);
    }
}

} // namespace haylen::xr
