#include "runtime/android/MouseWheel.hpp"

#include <android/input.h>

#include <cstdint>

#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/InputEvents.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

void MouseWheel::enableAxes() {
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_VSCROLL);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_HSCROLL);
}

// Android counts a step of a wheel as one, scrolling up and to the right with positive values, and places the pointer in pixels of the window, which the scale of the window turns into framebuffer pixels.
bool MouseWheel::handleEvent(const GameActivityMotionEvent& event) {
    if ((event.action & AMOTION_EVENT_ACTION_MASK) != AMOTION_EVENT_ACTION_SCROLL || event.pointerCount < 1) {
        return false;
    }

    const GameActivityPointerAxes& axes = event.pointers[0];
    const float scale = NativeWindow::getScale();
    const math::Vec2 position{GameActivityPointerAxes_getAxisValue(&axes, AMOTION_EVENT_AXIS_X) * scale, GameActivityPointerAxes_getAxisValue(&axes, AMOTION_EVENT_AXIS_Y) * scale};
    const std::uint64_t time = InputEvents::toEngineTime(event.eventTime * InputEvents::kNanosecondsPerMillisecond);
    Player::handleEvent({.type = Event::Type::MouseMove, .time = time, .position = position});
    Player::handleEvent({.type = Event::Type::MouseScroll, .time = time, .scroll = {-GameActivityPointerAxes_getAxisValue(&axes, AMOTION_EVENT_AXIS_HSCROLL), GameActivityPointerAxes_getAxisValue(&axes, AMOTION_EVENT_AXIS_VSCROLL)}});
    return true;
}

// The phases come in the order of `Event::ScrollPhase`, from `HaylenTouchpadSwipe`, and the place arrives in pixels of the window.
void MouseWheel::receiveTouchpadScroll(int phase, float x, float y, float deltaX, float deltaY, std::int64_t nanoseconds) {
    const auto scrollPhase = static_cast<Event::ScrollPhase>(phase);
    const math::Vec2 position{x, y};
    const std::uint64_t time = InputEvents::toEngineTime(nanoseconds);
    Runtime& runtime = Process::getCurrent().getCapabilities().get<Runtime>();
    runtime.postWindowEvent({.type = Event::Type::MouseMove, .time = time, .position = position});
    runtime.postWindowEvent({.type = Event::Type::MouseScroll, .time = time, .position = position, .scroll = {deltaX, deltaY}, .preciseScroll = true, .scrollPhase = scrollPhase});
}

} // namespace haylen::platform::android
