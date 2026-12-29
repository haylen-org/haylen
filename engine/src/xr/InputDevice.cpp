#include "xr/InputDevice.hpp"

#include <algorithm>

namespace haylen::xr {

// A source has one motor, so the stronger of the two motors of a gamepad sets its strength.
void InputDevice::rumble(const platform::Rumble& rumble) {
    session.pulse(id, std::max(rumble.low, rumble.high), rumble.duration);
}

} // namespace haylen::xr
