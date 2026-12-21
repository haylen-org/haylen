#include "platform/android/AndroidPointer.hpp"

#include <format>
#include <utility>

#include "haylen/input/MouseButton.hpp"
#include "haylen/platform/Event.hpp"
#include "platform/Process.hpp"
#include "platform/android/AndroidRuntime.hpp"

namespace haylen::platform {

AndroidPointer::AndroidPointer(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass pointer = jni->findClass("dev/haylen/HaylenPointer");
    setCursorMethod = jni->findMethod(pointer, "setCursor", "(I)V");
    setModeMethod = jni->findMethod(pointer, "setMode", "(I)V");
}

void AndroidPointer::setCursor(Window::Cursor value) {
    jni->call(setCursorMethod, {{.i = static_cast<jint>(value)}});
}

// Android keeps a pointer inside a window only by capturing it, so the confined modes, whose pointer moves and shows its place, are out of reach.
SystemAnswer AndroidPointer::setMouseMode(Window::MouseMode value) {
    if (value == Window::MouseMode::Confined || value == Window::MouseMode::ConfinedHidden) {
        return {.state = SystemAnswer::State::Unsupported, .message = std::format("Android keeps no pointer inside a window, so the mouse keeps its mode instead of \"{}\". The mode \"locked\" captures the pointer and reports how far it moves.", Window::mouseModeName(value))};
    }

    if (!jni->call(setModeMethod, {{.i = static_cast<jint>(value)}})) {
        return {.state = SystemAnswer::State::Unsupported, .message = std::format("Android could not take the mode \"{}\" of the mouse, and the log of the app tells why.", Window::mouseModeName(value))};
    }

    return {.state = SystemAnswer::State::Granted};
}

// A captured pointer stays where it was, at the place that the activity reports in pixels of the window, and reports how far the mouse moves in the same pixels.
void AndroidPointer::receiveMove(math::Vec2 position, math::Vec2 delta) {
    Process::getCurrent().getCapabilities().get<AndroidRuntime>().postWindowEvent({.type = Event::Type::MouseMove, .position = position, .delta = delta});
}

// The buttons arrive in the order of `input::MouseButton`.
void AndroidPointer::receiveButton(int button, bool pressed, math::Vec2 position) {
    const auto mouseButton = static_cast<input::MouseButton>(button);
    Process::getCurrent().getCapabilities().get<AndroidRuntime>().postWindowEvent({.type = pressed ? Event::Type::MouseDown : Event::Type::MouseUp, .mouseButton = mouseButton, .position = position});
}

// Android counts a step of a wheel as one, as the wheel of a pointer that moves freely does.
void AndroidPointer::receiveScroll(math::Vec2 position, math::Vec2 steps) {
    Process::getCurrent().getCapabilities().get<AndroidRuntime>().postWindowEvent({.type = Event::Type::MouseScroll, .position = position, .scroll = steps});
}

} // namespace haylen::platform
