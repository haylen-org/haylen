#include "haylen/xr/HitTest.hpp"

#include "haylen/xr/Session.hpp"

namespace haylen::xr {

void HitTest::remove() noexcept {
    if (session != nullptr) {
        session->removeHitTest(*this);
    }
}

} // namespace haylen::xr
