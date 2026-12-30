#include "runtime/ControllerRoute.hpp"

namespace haylen::platform {

void ControllerRoute::follow(Side wanted, bool buttonDown) noexcept {
    if (!buttonDown) {
        side = wanted;
    }
}

} // namespace haylen::platform
