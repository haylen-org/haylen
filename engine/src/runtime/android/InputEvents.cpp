#include "runtime/android/InputEvents.hpp"

#include <android/input.h>
#include <android/keycodes.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>

#include "haylen/platform/InputClock.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/android/Gamepads.hpp"
#include "runtime/android/MouseWheel.hpp"
#include "runtime/android/RotaryInput.hpp"

namespace haylen::platform::android {

bool InputEvents::wantsKey(const GameActivityKeyEvent& event, Gamepads& gamepads) {
    return toKey(event.keyCode) != input::Key::Unknown || typesCharacter(event) || gamepads.takesKey(event);
}

// A hardware keyboard types through the characters of its key events.
void InputEvents::dispatchKey(const GameActivityKeyEvent& event, Gamepads& gamepads) {
    if (gamepads.handleKey(event)) {
        return;
    }

    const bool pressed = event.action == AKEY_EVENT_ACTION_DOWN;
    const bool repeat = event.repeatCount > 0;
    const input::KeyModifiers modifiers = toModifiers(event.metaState);
    if (const input::Key key = toKey(event.keyCode); key != input::Key::Unknown) {
        Player::handleEvent({.type = pressed ? Event::Type::KeyDown : Event::Type::KeyUp, .key = key, .repeat = repeat, .modifiers = modifiers});
    }

    if (pressed && typesCharacter(event)) {
        Player::handleEvent({.type = Event::Type::Character, .repeat = repeat, .modifiers = modifiers, .character = static_cast<char32_t>(event.unicodeChar)});
    }
}

void InputEvents::enableAxes() {
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_PRESSURE);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_TILT);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_ORIENTATION);
}

MessageQueue::Motion InputEvents::copyMotion(const GameActivityMotionEvent& event) {
    MessageQueue::Motion motion{.event = event};
    motion.event.historySize = 0;
    motion.event.historicalEventTimesMillis = nullptr;
    motion.event.historicalEventTimesNanos = nullptr;
    motion.event.historicalAxisValues = nullptr;
    const bool touches = (event.source & AINPUT_SOURCE_CLASS_POINTER) != 0 && (event.action & AMOTION_EVENT_ACTION_MASK) == AMOTION_EVENT_ACTION_MOVE;
    if (!touches) {
        return motion;
    }

    const std::size_t pointers = std::min<std::size_t>(event.pointerCount, Event::kMaxTouchPoints);
    motion.samples.resize(static_cast<std::size_t>(std::max(GameActivityMotionEvent_getHistorySize(&event), 0)));
    for (std::size_t index = 0; index < motion.samples.size(); ++index) {
        const auto place = static_cast<int>(index);
        MessageQueue::Motion::Sample& sample = motion.samples[index];
        sample.nanoseconds = event.historicalEventTimesNanos[index];
        for (std::size_t pointer = 0; pointer < pointers; ++pointer) {
            const auto finger = static_cast<int>(pointer);
            sample.positions[pointer] = {GameActivityMotionEvent_getHistoricalX(&event, finger, place), GameActivityMotionEvent_getHistoricalY(&event, finger, place)};
        }
    }

    return motion;
}

void InputEvents::dispatchMotion(const MessageQueue::Motion& motion, Gamepads& gamepads) {
    const GameActivityMotionEvent& event = motion.event;
    if (gamepads.handleMotion(event) || RotaryInput::handleEvent(event) || MouseWheel::handleEvent(event) || dispatchHover(event)) {
        return;
    }

    dispatchTouches(motion);
}

// A pen that comes near the screen enters, moves the pointer while it hovers and leaves, which the activity hands over from the hover events of its surface.
bool InputEvents::dispatchHover(const GameActivityMotionEvent& event) {
    const std::int32_t action = event.action & AMOTION_EVENT_ACTION_MASK;
    Event::Type type = Event::Type::MouseMove;
    if (action == AMOTION_EVENT_ACTION_HOVER_ENTER) {
        type = Event::Type::MouseEnter;
    } else if (action == AMOTION_EVENT_ACTION_HOVER_EXIT) {
        type = Event::Type::MouseLeave;
    } else if (action != AMOTION_EVENT_ACTION_HOVER_MOVE) {
        return false;
    }

    if (event.pointerCount < 1 || !isPen(event.pointers[0])) {
        return false;
    }

    const GameActivityPointerAxes& pointer = event.pointers[0];
    const float scale = NativeWindow::getScale();
    const math::Vec2 position{GameActivityPointerAxes_getX(&pointer) * scale, GameActivityPointerAxes_getY(&pointer) * scale};
    Player::handleEvent({.type = type, .modifiers = toModifiers(event.metaState), .fromPen = true, .pen = readPen(pointer), .position = position});
    return true;
}

// Fingers, pens and the buttons of mice all reach the app as touches, at positions that the scale of the window turns into framebuffer pixels, and a pen with what it reports. A finger that goes down or up while others stay is the only one that changed. The samples that Android batched into a move since the last one reach the app first, each with its own time, so the speed of a finger reads every sample of the screen. A finger that Android takes back while others stay, such as a palm beside a pen, goes up with the flag that cancels it.
void InputEvents::dispatchTouches(const MessageQueue::Motion& motion) {
    const GameActivityMotionEvent& event = motion.event;
    const std::int32_t action = event.action & AMOTION_EVENT_ACTION_MASK;
    const std::optional<Event::Type> type = toTouchType(action, event.flags);
    if ((event.source & AINPUT_SOURCE_CLASS_POINTER) == 0 || !type) {
        return;
    }

    const bool single = action == AMOTION_EVENT_ACTION_POINTER_DOWN || action == AMOTION_EVENT_ACTION_POINTER_UP;
    const auto changedIndex = static_cast<std::size_t>((event.action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    const float scale = NativeWindow::getScale();
    Event touches{.type = *type, .time = toEngineTime(event.eventTime * kNanosecondsPerMillisecond), .modifiers = toModifiers(event.metaState)};
    touches.touchCount = std::min<std::size_t>(event.pointerCount, Event::kMaxTouchPoints);
    if (*type == Event::Type::TouchMoved) {
        dispatchSamples(motion, touches, scale);
    }

    for (std::size_t index = 0; index < touches.touchCount; ++index) {
        const GameActivityPointerAxes& pointer = event.pointers[index];
        const math::Vec2 position{GameActivityPointerAxes_getX(&pointer) * scale, GameActivityPointerAxes_getY(&pointer) * scale};
        const bool pen = isPen(pointer);
        touches.touches[index] = {.id = static_cast<std::uint64_t>(pointer.id), .position = position, .changed = !single || index == changedIndex, .fromPen = pen, .pen = pen ? readPen(pointer) : Pen{}};
    }

    Player::handleEvent(touches);
}

void InputEvents::dispatchSamples(const MessageQueue::Motion& motion, const Event& current, float scale) {
    for (const MessageQueue::Motion::Sample& sample : motion.samples) {
        Event moved = current;
        moved.time = toEngineTime(sample.nanoseconds);
        for (std::size_t index = 0; index < moved.touchCount; ++index) {
            const GameActivityPointerAxes& pointer = motion.event.pointers[index];
            const bool pen = isPen(pointer);
            moved.touches[index] = {.id = static_cast<std::uint64_t>(pointer.id), .position = sample.positions[index] * scale, .changed = true, .fromPen = pen, .pen = pen ? readPen(pointer) : Pen{}};
        }

        Player::handleEvent(moved);
    }
}

// GameActivity hands the time of a motion event in the whole milliseconds of the uptime of Android, and its history in those milliseconds as nanoseconds, a clock that counts as `CLOCK_MONOTONIC` does, so each time reaches the clock of the engine by its age there.
std::uint64_t InputEvents::toEngineTime(std::int64_t nanoseconds) noexcept {
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    const std::int64_t monotonic = static_cast<std::int64_t>(now.tv_sec) * kNanosecondsPerSecond + static_cast<std::int64_t>(now.tv_nsec);
    return InputClock::ago(monotonic - nanoseconds);
}

bool InputEvents::isPen(const GameActivityPointerAxes& pointer) noexcept {
    return pointer.toolType == AMOTION_EVENT_TOOL_TYPE_STYLUS || pointer.toolType == AMOTION_EVENT_TOOL_TYPE_ERASER;
}

// Android reports how far a pen leans from upright and the direction its tip points to, clockwise from the top of the screen, which the engine turns into the lean of its top toward the right and toward the bottom. Android reports no turn of the barrel.
Pen InputEvents::readPen(const GameActivityPointerAxes& pointer) noexcept {
    const float lean = GameActivityPointerAxes_getAxisValue(&pointer, AMOTION_EVENT_AXIS_TILT);
    const float direction = GameActivityPointerAxes_getAxisValue(&pointer, AMOTION_EVENT_AXIS_ORIENTATION);
    const float across = std::sin(lean);
    const float upright = std::cos(lean);
    const math::Vec2 tilt{std::atan2(-std::sin(direction) * across, upright), std::atan2(std::cos(direction) * across, upright)};
    return {.pressure = GameActivityPointerAxes_getAxisValue(&pointer, AMOTION_EVENT_AXIS_PRESSURE), .tilt = tilt};
}

bool InputEvents::typesCharacter(const GameActivityKeyEvent& event) noexcept {
    return event.unicodeChar >= 32 && event.unicodeChar != 127;
}

// The center of a directional pad confirms like enter, and the play and pause key of TV remotes pauses.
input::Key InputEvents::toKey(std::int32_t code) noexcept {
    if (code >= AKEYCODE_A && code <= AKEYCODE_Z) {
        return static_cast<input::Key>(static_cast<int>(input::Key::A) + code - AKEYCODE_A);
    }

    if (code >= AKEYCODE_0 && code <= AKEYCODE_9) {
        return static_cast<input::Key>(static_cast<int>(input::Key::Digit0) + code - AKEYCODE_0);
    }

    if (code >= AKEYCODE_NUMPAD_0 && code <= AKEYCODE_NUMPAD_9) {
        return static_cast<input::Key>(static_cast<int>(input::Key::Keypad0) + code - AKEYCODE_NUMPAD_0);
    }

    if (code >= AKEYCODE_F1 && code <= AKEYCODE_F12) {
        return static_cast<input::Key>(static_cast<int>(input::Key::F1) + code - AKEYCODE_F1);
    }

    switch (code) {
    case AKEYCODE_SPACE:
        return input::Key::Space;
    case AKEYCODE_APOSTROPHE:
        return input::Key::Apostrophe;
    case AKEYCODE_COMMA:
        return input::Key::Comma;
    case AKEYCODE_MINUS:
        return input::Key::Minus;
    case AKEYCODE_PERIOD:
        return input::Key::Period;
    case AKEYCODE_SLASH:
        return input::Key::Slash;
    case AKEYCODE_SEMICOLON:
        return input::Key::Semicolon;
    case AKEYCODE_EQUALS:
        return input::Key::Equal;
    case AKEYCODE_LEFT_BRACKET:
        return input::Key::LeftBracket;
    case AKEYCODE_BACKSLASH:
        return input::Key::Backslash;
    case AKEYCODE_RIGHT_BRACKET:
        return input::Key::RightBracket;
    case AKEYCODE_GRAVE:
        return input::Key::GraveAccent;
    case AKEYCODE_ESCAPE:
        return input::Key::Escape;
    case AKEYCODE_ENTER:
    case AKEYCODE_DPAD_CENTER:
        return input::Key::Enter;
    case AKEYCODE_TAB:
        return input::Key::Tab;
    case AKEYCODE_DEL:
        return input::Key::Backspace;
    case AKEYCODE_INSERT:
        return input::Key::Insert;
    case AKEYCODE_FORWARD_DEL:
        return input::Key::Delete;
    case AKEYCODE_DPAD_RIGHT:
        return input::Key::Right;
    case AKEYCODE_DPAD_LEFT:
        return input::Key::Left;
    case AKEYCODE_DPAD_DOWN:
        return input::Key::Down;
    case AKEYCODE_DPAD_UP:
        return input::Key::Up;
    case AKEYCODE_PAGE_UP:
        return input::Key::PageUp;
    case AKEYCODE_PAGE_DOWN:
        return input::Key::PageDown;
    case AKEYCODE_MOVE_HOME:
        return input::Key::Home;
    case AKEYCODE_MOVE_END:
        return input::Key::End;
    case AKEYCODE_CAPS_LOCK:
        return input::Key::CapsLock;
    case AKEYCODE_SCROLL_LOCK:
        return input::Key::ScrollLock;
    case AKEYCODE_NUM_LOCK:
        return input::Key::NumLock;
    case AKEYCODE_SYSRQ:
        return input::Key::PrintScreen;
    case AKEYCODE_BREAK:
    case AKEYCODE_MEDIA_PLAY_PAUSE:
        return input::Key::Pause;
    case AKEYCODE_NUMPAD_DOT:
        return input::Key::KeypadDecimal;
    case AKEYCODE_NUMPAD_DIVIDE:
        return input::Key::KeypadDivide;
    case AKEYCODE_NUMPAD_MULTIPLY:
        return input::Key::KeypadMultiply;
    case AKEYCODE_NUMPAD_SUBTRACT:
        return input::Key::KeypadSubtract;
    case AKEYCODE_NUMPAD_ADD:
        return input::Key::KeypadAdd;
    case AKEYCODE_NUMPAD_ENTER:
        return input::Key::KeypadEnter;
    case AKEYCODE_NUMPAD_EQUALS:
        return input::Key::KeypadEqual;
    case AKEYCODE_SHIFT_LEFT:
        return input::Key::LeftShift;
    case AKEYCODE_CTRL_LEFT:
        return input::Key::LeftControl;
    case AKEYCODE_ALT_LEFT:
        return input::Key::LeftAlt;
    case AKEYCODE_META_LEFT:
        return input::Key::LeftSuper;
    case AKEYCODE_SHIFT_RIGHT:
        return input::Key::RightShift;
    case AKEYCODE_CTRL_RIGHT:
        return input::Key::RightControl;
    case AKEYCODE_ALT_RIGHT:
        return input::Key::RightAlt;
    case AKEYCODE_META_RIGHT:
        return input::Key::RightSuper;
    case AKEYCODE_MENU:
        return input::Key::Menu;
    default:
        return input::Key::Unknown;
    }
}

input::KeyModifiers InputEvents::toModifiers(std::int32_t metaState) noexcept {
    return {.shift = (metaState & AMETA_SHIFT_ON) != 0, .control = (metaState & AMETA_CTRL_ON) != 0, .alt = (metaState & AMETA_ALT_ON) != 0, .super = (metaState & AMETA_META_ON) != 0};
}

std::optional<Event::Type> InputEvents::toTouchType(std::int32_t action, std::int32_t flags) noexcept {
    switch (action) {
    case AMOTION_EVENT_ACTION_DOWN:
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
        return Event::Type::TouchBegan;
    case AMOTION_EVENT_ACTION_MOVE:
        return Event::Type::TouchMoved;
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
        return (flags & kCanceledFlag) != 0 ? Event::Type::TouchCancelled : Event::Type::TouchEnded;
    case AMOTION_EVENT_ACTION_CANCEL:
        return Event::Type::TouchCancelled;
    default:
        return std::nullopt;
    }
}

} // namespace haylen::platform::android
