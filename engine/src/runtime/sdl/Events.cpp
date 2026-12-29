#include "runtime/sdl/Events.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include "haylen/math/Math.hpp"
#include "haylen/platform/InputClock.hpp"
#include "runtime/sdl/Keys.hpp"

namespace haylen::platform::sdl {

// Every event takes the time that SDL gave its source, in the clock of the engine by its age in the clock of SDL. SDL stamps the input with the times of the system where the system gives them, such as the time of a touch of UIKit and of an event of AppKit, which it counts from the first of them, the time of a message of Windows and that of an event of Wayland, and with the time it reads the input otherwise.
void Events::translate(const SDL_Event& source, const Context& context, std::vector<platform::Event>& events) {
    const std::size_t first = events.size();
    append(source, context, events);
    const auto age = static_cast<std::int64_t>(SDL_GetTicksNS() - source.common.timestamp);
    const std::uint64_t time = InputClock::ago(age);
    for (std::size_t index = first; index < events.size(); ++index) {
        events[index].time = time;
    }
}

void Events::append(const SDL_Event& source, const Context& context, std::vector<platform::Event>& events) {
    switch (source.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (const std::optional<platform::Event> key = translateKey(source.key)) {
            events.push_back(*key);
        }

        return;
    case SDL_EVENT_TEXT_INPUT:
        appendText(source.text.text, context, events);
        return;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_WHEEL:
        if (const std::optional<platform::Event> pointer = translatePointer(source, context.density, context.modifiers, context.rawMotion)) {
            events.push_back(*pointer);
        }

        return;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (!kRemote) {
            appendTouch(source.tfinger, context, events);
        }

        return;
    case SDL_EVENT_PEN_PROXIMITY_IN:
    case SDL_EVENT_PEN_PROXIMITY_OUT:
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_MOTION:
    case SDL_EVENT_PEN_AXIS:
        if (const std::optional<platform::Event> pen = translatePen(source, context)) {
            events.push_back(*pen);
        }

        return;
    case SDL_EVENT_QUIT:
        events.push_back({.type = platform::Event::Type::QuitRequested});
        return;
    default:
        break;
    }

    // The services of each platform report the displays too, and the engine publishes only what changed, so a report of both reaches the app once.
    if (source.type >= SDL_EVENT_DISPLAY_FIRST && source.type <= SDL_EVENT_DISPLAY_LAST) {
        events.push_back({.type = platform::Event::Type::DisplaysChanged});
        return;
    }

    if (source.type >= SDL_EVENT_WINDOW_FIRST && source.type <= SDL_EVENT_WINDOW_LAST) {
        if (const std::optional<platform::Event> window = translateWindow(source, context)) {
            events.push_back(*window);
        }

        return;
    }

    if (const std::optional<platform::Event> app = translateApp(source)) {
        events.push_back(*app);
    }
}

// Buttons beyond the five that the engine names, such as those of a mouse with many keys, reach the app as nothing. The wheels of SDL scroll right with positive steps, while the engine scrolls left with them.
std::optional<platform::Event> Events::translatePointer(const SDL_Event& source, float scale, SDL_Keymod modifiers, bool rawMotion) noexcept {
    const input::KeyModifiers held = toModifiers(modifiers);
    switch (source.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const std::optional<input::MouseButton> button = toMouseButton(source.button.button);
        if (!button) {
            return std::nullopt;
        }

        const platform::Event::Type type = source.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? platform::Event::Type::MouseDown : platform::Event::Type::MouseUp;
        return platform::Event{.type = type, .modifiers = held, .mouseButton = *button, .position = {source.button.x * scale, source.button.y * scale}};
    }
    case SDL_EVENT_MOUSE_MOTION: {
        const math::Vec2 rawDelta = rawMotion ? math::Vec2{source.motion.xrel, source.motion.yrel} : math::Vec2{};
        return platform::Event{.type = platform::Event::Type::MouseMove, .modifiers = held, .position = {source.motion.x * scale, source.motion.y * scale}, .delta = {source.motion.xrel * scale, source.motion.yrel * scale}, .rawDelta = rawDelta};
    }
    case SDL_EVENT_MOUSE_WHEEL:
        return platform::Event{.type = platform::Event::Type::MouseScroll, .modifiers = held, .position = {source.wheel.mouse_x * scale, source.wheel.mouse_y * scale}, .scroll = {-source.wheel.x, source.wheel.y}};
    default:
        return std::nullopt;
    }
}

SDL_WindowID Events::getWindowId(const SDL_Event& source) noexcept {
    if (source.type >= SDL_EVENT_WINDOW_FIRST && source.type <= SDL_EVENT_WINDOW_LAST) {
        return source.window.windowID;
    }

    switch (source.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        return source.key.windowID;
    case SDL_EVENT_TEXT_INPUT:
        return source.text.windowID;
    case SDL_EVENT_TEXT_EDITING:
        return source.edit.windowID;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return source.button.windowID;
    case SDL_EVENT_MOUSE_MOTION:
        return source.motion.windowID;
    case SDL_EVENT_MOUSE_WHEEL:
        return source.wheel.windowID;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        return source.tfinger.windowID;
    case SDL_EVENT_PEN_PROXIMITY_IN:
    case SDL_EVENT_PEN_PROXIMITY_OUT:
        return source.pproximity.windowID;
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_UP:
        return source.ptouch.windowID;
    case SDL_EVENT_PEN_MOTION:
        return source.pmotion.windowID;
    case SDL_EVENT_PEN_BUTTON_DOWN:
    case SDL_EVENT_PEN_BUTTON_UP:
        return source.pbutton.windowID;
    case SDL_EVENT_PEN_AXIS:
        return source.paxis.windowID;
    case SDL_EVENT_DROP_BEGIN:
    case SDL_EVENT_DROP_FILE:
    case SDL_EVENT_DROP_TEXT:
    case SDL_EVENT_DROP_POSITION:
    case SDL_EVENT_DROP_COMPLETE:
        return source.drop.windowID;
    default:
        return 0;
    }
}

// The end of a drag names no place, and one without a file left the window or carried something else, such as a text.
std::optional<FileDropRelay::News> Events::takeDrop(const SDL_DropEvent& source, float density) {
    using Kind = FileDropRelay::News::Kind;
    if (source.windowID == 0) {
        return std::nullopt;
    }

    if (source.type == SDL_EVENT_DROP_POSITION) {
        return FileDropRelay::News{.kind = Kind::Moved, .drop = {.paths = {}, .position = {source.x * density, source.y * density}}};
    }

    if (source.type == SDL_EVENT_DROP_FILE) {
        dropped.emplace_back(source.data);
        return std::nullopt;
    }

    if (source.type != SDL_EVENT_DROP_COMPLETE) {
        return std::nullopt;
    }

    if (dropped.empty()) {
        return FileDropRelay::News{.kind = Kind::Left, .drop = {}};
    }

    return FileDropRelay::News{.kind = Kind::Dropped, .drop = {.paths = std::exchange(dropped, {}), .position = {source.x * density, source.y * density}}};
}

bool Events::isOfClosedWindow(const SDL_Event& source) noexcept {
    const SDL_WindowID window = getWindowId(source);
    return window != 0 && SDL_GetWindowFromID(window) == nullptr;
}

bool Events::isPlatformBack(const SDL_Event& source) noexcept {
    return (source.type == SDL_EVENT_KEY_DOWN || source.type == SDL_EVENT_KEY_UP) && isBackKey(source.key.scancode);
}

// SDL turns the Menu press of the remote into escape.
bool Events::isBackKey(SDL_Scancode scancode) noexcept {
    return kRemote && scancode == SDL_SCANCODE_ESCAPE;
}

input::KeyModifiers Events::toModifiers(SDL_Keymod modifiers) noexcept {
    return {.shift = (modifiers & SDL_KMOD_SHIFT) != 0U, .control = (modifiers & SDL_KMOD_CTRL) != 0U, .alt = (modifiers & SDL_KMOD_ALT) != 0U, .super = (modifiers & SDL_KMOD_GUI) != 0U};
}

std::optional<input::MouseButton> Events::toMouseButton(std::uint8_t button) noexcept {
    switch (button) {
    case SDL_BUTTON_LEFT:
        return input::MouseButton::Left;
    case SDL_BUTTON_RIGHT:
        return input::MouseButton::Right;
    case SDL_BUTTON_MIDDLE:
        return input::MouseButton::Middle;
    case SDL_BUTTON_X1:
        return input::MouseButton::Back;
    case SDL_BUTTON_X2:
        return input::MouseButton::Forward;
    default:
        return std::nullopt;
    }
}

std::optional<platform::Event> Events::translateKey(const SDL_KeyboardEvent& source) noexcept {
    const platform::Event::Type type = source.down ? platform::Event::Type::KeyDown : platform::Event::Type::KeyUp;
    const input::Key key = Keys::fromScancode(source.scancode);
    if (key == input::Key::Unknown) {
        return std::nullopt;
    }

    if (source.scancode < SDL_SCANCODE_COUNT) {
        held.set(static_cast<std::size_t>(source.scancode), source.down);
    }

    return platform::Event{.type = type, .key = key, .repeat = source.repeat, .fromBackButton = isBackKey(source.scancode), .modifiers = toModifiers(source.mod)};
}

// A desktop window that comes back from the taskbar resumes the app, while a window that only leaves its maximized size does not.
std::optional<platform::Event> Events::translateWindow(const SDL_Event& source, const Context& context) noexcept {
    switch (source.type) {
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    case SDL_EVENT_WINDOW_METAL_VIEW_RESIZED:
        return platform::Event{.type = platform::Event::Type::Resized};
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        return kAppStates ? std::nullopt : translateFocus(source.type == SDL_EVENT_WINDOW_FOCUS_GAINED, context);
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        return platform::Event{.type = platform::Event::Type::WindowMoved};
    case SDL_EVENT_WINDOW_MOUSE_ENTER:
        return platform::Event{.type = platform::Event::Type::MouseEnter};
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        return platform::Event{.type = platform::Event::Type::MouseLeave};
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return platform::Event{.type = platform::Event::Type::QuitRequested};
    case SDL_EVENT_WINDOW_MINIMIZED:
        if (kAppStates) {
            return std::nullopt;
        }

        minimized = true;
        return platform::Event{.type = platform::Event::Type::Suspended};
    case SDL_EVENT_WINDOW_RESTORED:
        if (kAppStates || !minimized) {
            return std::nullopt;
        }

        minimized = false;
        return platform::Event{.type = platform::Event::Type::Resumed};
    default:
        return std::nullopt;
    }
}

// The windows of a desktop app share its focus, so the keyboard that goes from the window of the app to the window of an output or back keeps the app focused, and the app loses the focus once the keyboard leaves every window of the app, whichever window it leaves from.
std::optional<platform::Event> Events::translateFocus(bool gained, const Context& context) noexcept {
    if (!gained && context.appHoldsKeyboard) {
        return std::nullopt;
    }

    if (focused == gained) {
        return std::nullopt;
    }

    focused = gained;
    return platform::Event{.type = gained ? platform::Event::Type::FocusGained : platform::Event::Type::FocusLost};
}

// The scene of a UIKit app that resigns active, under the app switcher, Control Center or a call, loses the focus while its frames go on, and the app suspends only once the scene enters the background. SDL reports each change for the scene and again for the application, and the app hears it once.
std::optional<platform::Event> Events::translateApp(const SDL_Event& source) noexcept {
    platform::Event::Type type = platform::Event::Type::FocusGained;
    switch (source.type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        type = platform::Event::Type::FocusLost;
        break;
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        type = platform::Event::Type::Suspended;
        break;
    case SDL_EVENT_WILL_ENTER_FOREGROUND:
        type = platform::Event::Type::Resumed;
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        type = platform::Event::Type::FocusGained;
        break;
    default:
        return std::nullopt;
    }

    if (type == appState) {
        return std::nullopt;
    }

    appState = type;
    return platform::Event{.type = type};
}

// A pen that comes near the screen enters, moves the pointer while it hovers and leaves, with what it reported in the axes that SDL sends before each change. The touch of a pen reaches the app through the finger that SDL reports for it.
std::optional<platform::Event> Events::translatePen(const SDL_Event& source, const Context& context) {
    switch (source.type) {
    case SDL_EVENT_PEN_AXIS:
        readPenAxis(source.paxis);
        return std::nullopt;
    case SDL_EVENT_PEN_DOWN:
        touchingPen = source.ptouch.which;
        return std::nullopt;
    case SDL_EVENT_PEN_PROXIMITY_IN:
        return platform::Event{.type = platform::Event::Type::MouseEnter, .fromPen = true, .pen = findPen(source.pproximity.which)};
    case SDL_EVENT_PEN_PROXIMITY_OUT:
        return platform::Event{.type = platform::Event::Type::MouseLeave, .fromPen = true, .pen = findPen(source.pproximity.which)};
    case SDL_EVENT_PEN_MOTION: {
        if ((source.pmotion.pen_state & SDL_PEN_INPUT_DOWN) != 0U) {
            return std::nullopt;
        }

        const math::Vec2 position{source.pmotion.x * context.density, source.pmotion.y * context.density};
        return platform::Event{.type = platform::Event::Type::MouseMove, .modifiers = toModifiers(context.modifiers), .fromPen = true, .pen = findPen(source.pmotion.which), .position = position};
    }
    default:
        return std::nullopt;
    }
}

Pen& Events::findPen(SDL_PenID id) {
    const auto found = std::ranges::find(pens, id, &PenReading::id);
    if (found != pens.end()) {
        return found->pen;
    }

    return pens.emplace_back(PenReading{.id = id}).pen;
}

// SDL reports the pressure from 0 to 1, and the tilts and the turn of the barrel in degrees.
void Events::readPenAxis(const SDL_PenAxisEvent& source) {
    Pen& pen = findPen(source.which);
    switch (source.axis) {
    case SDL_PEN_AXIS_PRESSURE:
        pen.pressure = source.value;
        return;
    case SDL_PEN_AXIS_XTILT:
        pen.tilt.x = math::Math::radians(source.value);
        return;
    case SDL_PEN_AXIS_YTILT:
        pen.tilt.y = math::Math::radians(source.value);
        return;
    case SDL_PEN_AXIS_ROTATION:
        pen.rotation = math::Math::radians(source.value);
        return;
    default:
        return;
    }
}

void Events::appendText(const char* text, const Context& context, std::vector<platform::Event>& events) {
    const input::KeyModifiers held = toModifiers(context.modifiers);
    std::size_t left = std::strlen(text);
    while (left > 0) {
        const Uint32 character = SDL_StepUTF8(&text, &left);
        if (character != 0 && character != SDL_INVALID_UNICODE_CODEPOINT) {
            events.push_back({.type = platform::Event::Type::Character, .modifiers = held, .character = static_cast<char32_t>(character)});
        }
    }
}

void Events::appendTouch(const SDL_TouchFingerEvent& source, const Context& context, std::vector<platform::Event>& events) {
    Touches::Phase phase = Touches::Phase::Moved;
    if (source.type == SDL_EVENT_FINGER_DOWN) {
        phase = Touches::Phase::Began;
    } else if (source.type == SDL_EVENT_FINGER_UP) {
        phase = Touches::Phase::Ended;
    } else if (source.type == SDL_EVENT_FINGER_CANCELED) {
        phase = Touches::Phase::Cancelled;
    }

    const math::Vec2 position{source.x * context.framebuffer.x, source.y * context.framebuffer.y};
    const std::optional<Pen> pen = source.touchID == SDL_PEN_TOUCHID ? std::optional<Pen>(findPen(touchingPen)) : std::nullopt;
    if (std::optional<platform::Event> touch = touches.change(static_cast<std::uint64_t>(source.fingerID), phase, position, toModifiers(context.modifiers), pen)) {
        events.push_back(std::move(*touch));
    }
}

} // namespace haylen::platform::sdl
