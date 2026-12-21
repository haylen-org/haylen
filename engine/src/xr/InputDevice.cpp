#include "xr/InputDevice.hpp"

#include <algorithm>

namespace haylen::xr {

// A source has one motor, so the stronger of the two motors of a gamepad sets its strength.
void InputDevice::rumble(float low, float high, float seconds) {
    session.pulse(id, std::max(low, high), seconds);
}

} // namespace haylen::xr
