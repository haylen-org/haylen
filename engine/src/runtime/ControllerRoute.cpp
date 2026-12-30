#include "runtime/ControllerRoute.hpp"

namespace haylen::platform {

void ControllerRoute::follow(Side wanted, bool buttonDown) noexcept {
    if (!buttonDown) {
        side = wanted;
    }
}

bool ControllerRoute::takesPress(bool goesBack, bool keyboardLeaving, bool backToSystem) const noexcept {
    return side == Side::App || (keyboardLeaving && !(goesBack && backToSystem));
}

} // namespace haylen::platform
