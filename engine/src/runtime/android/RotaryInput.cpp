#include "runtime/android/RotaryInput.hpp"

#include <android/input.h>

#include <cstdint>

#include "runtime/Player.hpp"

namespace haylen::platform::android {

void RotaryInput::enableAxes() {
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_SCROLL);
}

// Android reports a clockwise turn of the crown or the bezel with negative values of the scroll axis, which moves the content of a list forward.
bool RotaryInput::handleEvent(const GameActivityMotionEvent& event) {
    const auto source = static_cast<std::uint32_t>(event.source);
    const bool rotary = (source & AINPUT_SOURCE_ROTARY_ENCODER) == AINPUT_SOURCE_ROTARY_ENCODER;
    if (!rotary || (event.action & AMOTION_EVENT_ACTION_MASK) != AMOTION_EVENT_ACTION_SCROLL || event.pointerCount < 1) {
        return false;
    }

    const float scroll = GameActivityPointerAxes_getAxisValue(&event.pointers[0], AMOTION_EVENT_AXIS_SCROLL);
    Player::handleEvent({.type = Event::Type::Rotary, .rotation = -scroll});
    return true;
}

} // namespace haylen::platform::android
