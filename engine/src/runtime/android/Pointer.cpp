#include "runtime/android/Pointer.hpp"

#include <format>
#include <utility>

#include "haylen/input/MouseButton.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

Pointer::Pointer(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass pointer = jni->findClass("dev/haylen/HaylenPointer");
    setCursorMethod = jni->findMethod(pointer, "setCursor", "(I)V");
    setModeMethod = jni->findMethod(pointer, "setMode", "(IZ)V");
}

void Pointer::setCursor(platform::Window::Cursor value) {
    jni->call(setCursorMethod, {{.i = static_cast<jint>(value)}});
}

// Android keeps a pointer inside a window only by capturing it, so the confined modes, whose pointer moves and shows its place, are out of reach.
SystemAnswer Pointer::setMouseMode(platform::Window::MouseMode value, bool raw) {
    if (value == platform::Window::MouseMode::Confined || value == platform::Window::MouseMode::ConfinedHidden) {
        return {.state = SystemAnswer::State::Unsupported, .message = std::format("Android keeps no pointer inside a window, so the mouse keeps its mode instead of \"{}\". The mode \"locked\" captures the pointer and reports how far it moves.", platform::Window::mouseModeName(value))};
    }

    if (!jni->call(setModeMethod, {{.i = static_cast<jint>(value)}, {.z = raw ? JNI_TRUE : JNI_FALSE}})) {
        return {.state = SystemAnswer::State::Unsupported, .message = std::format("Android could not take the mode \"{}\" of the mouse, and the log of the app tells why.", platform::Window::mouseModeName(value))};
    }

    return {.state = SystemAnswer::State::Granted};
}

// A captured pointer stays where it was, at the place that the activity reports in pixels of the window, and reports how far the mouse moves in the counts of the device, which the runtime scales into the delta of the window and keeps as they are in the raw delta that the app asked for.
void Pointer::receiveMove(math::Vec2 position, math::Vec2 delta, bool raw) {
    const math::Vec2 rawDelta = raw ? delta : math::Vec2{};
    Process::getCurrent().getCapabilities().get<Runtime>().postWindowEvent({.type = Event::Type::MouseMove, .position = position, .delta = delta, .rawDelta = rawDelta});
}

// The buttons arrive in the order of `input::MouseButton`.
void Pointer::receiveButton(int button, bool pressed, math::Vec2 position) {
    const auto mouseButton = static_cast<input::MouseButton>(button);
    Process::getCurrent().getCapabilities().get<Runtime>().postWindowEvent({.type = pressed ? Event::Type::MouseDown : Event::Type::MouseUp, .mouseButton = mouseButton, .position = position});
}

// Android counts a step of a wheel as one, as the wheel of a pointer that moves freely does.
void Pointer::receiveScroll(math::Vec2 position, math::Vec2 steps) {
    Process::getCurrent().getCapabilities().get<Runtime>().postWindowEvent({.type = Event::Type::MouseScroll, .position = position, .scroll = steps});
}

} // namespace haylen::platform::android
