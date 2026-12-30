#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Pen.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TouchPoint.hpp"

namespace haylen::platform {

// Platform event with positions in framebuffer pixels. The engine converts positions to design coordinates.
struct Event {
    enum class Type : std::uint8_t {
        KeyDown,
        KeyUp,
        Character,
        MouseDown,
        MouseUp,
        MouseMove,
        MouseScroll,
        MouseEnter,
        MouseLeave,
        TouchBegan,
        TouchMoved,
        TouchEnded,
        TouchCancelled,
        Resized,
        Suspended,
        Resumed,
        FocusGained,
        FocusLost,
        QuitRequested,
        LowMemory,
        TextEdited,
        TextAction,
        KeyboardChanged,
        NetworkChanged,
        InterruptionBegan,
        InterruptionEnded,
        WindowMoved,
        DisplaysChanged,
        OutputChanged,
        AudioServicesReset,
        WindowAttached,
        WindowDetached,
        TextCommand,
        TextAutofilled,
        Rotary,
    };

    // The phase of the gesture a scroll belongs to, for precise devices that report one, such as the trackpads of macOS and the two-finger swipes of touchpads on Android 14 and later: the fingers touch the device, move and leave it, and the momentum that the system adds once they left arrives in its own phase. Wheels and the other precise devices report none.
    enum class ScrollPhase : std::uint8_t {
        None,
        Began,
        Changed,
        Ended,
        Momentum,
    };

    // How short of memory the device is, as `LowMemory` reports it: a warning that the app should free what it can rebuild, or a critical level at which the system ends apps soon.
    enum class MemoryLevel : std::uint8_t {
        Warning,
        Critical,
    };

    static constexpr std::size_t kMaxTouchPoints = 10;

    Type type = Type::KeyDown;

    // The moment the system took the input, in nanoseconds of `InputClock`, such as the moment a finger touched the screen at its position, which the speed of a finger reads. An input without one, such as one that an app posts, reads as taken when the engine receives it.
    std::uint64_t time = 0;
    input::Key key = input::Key::Unknown;
    bool repeat = false;
    // Whether the plain on-screen keyboard typed the key, which the player works with the device in hand, so the key never makes the keyboard the last device used.
    bool typedOnScreen = false;
    // Whether the back button of the platform pressed the key, such as the Menu button of the Apple TV remote or the back of Android, which reaches the app as escape.
    bool fromBackButton = false;
    input::KeyModifiers modifiers{};
    char32_t character = 0;
    input::MouseButton mouseButton = input::MouseButton::Left;
    // Whether a finger drives the mouse event through `input.touchAsMouse`, which reaches the app while the UI follows the finger itself.
    bool fromTouch = false;
    // Whether the engine placed the fingers of a move where they are at the time of the frame, between the touches of the screen or a little ahead of the last one, instead of the screen. A drawing app that wants the touches alone leaves such a move out.
    bool resampled = false;
    // Whether a pen that hovers above the screen without touching it moves the pointer, enters or leaves, with what it reports in `pen`. A pen that touches the screen is a touch whose point is from the pen.
    bool fromPen = false;
    Pen pen{};
    math::Vec2 position{};
    math::Vec2 delta{};
    // How far a locked mouse moved in the counts of the device, without the acceleration of the system, while `Window::setMouseMode` holds it with the option `raw`, and zero otherwise.
    math::Vec2 rawDelta{};
    // A scroll moves by the points of the screen that a precise device, such as a trackpad, reports when `preciseScroll` is set, and by steps of a wheel otherwise, with positive values for scrolling up and to the left.
    math::Vec2 scroll{};
    bool preciseScroll = false;
    ScrollPhase scrollPhase = ScrollPhase::None;
    // How far a rotary input turned, such as the crown or the bezel of a watch, in steps of the device, with positive values clockwise.
    float rotation = 0.0F;
    std::array<TouchPoint, kMaxTouchPoints> touches{};
    std::size_t touchCount = 0;

    // A native text field reports its edits in `textEdit`, its actions in `textAction` and the commands of the edit menu of the system in `textCommand` for the field in `textEdit.field`, and a value that the system fills into a field of a form in `textEdit.text`.
    TextInput::Edit textEdit{};
    TextInput::Action textAction = TextInput::Action::Submit;
    TextInput::EditCommand textCommand = TextInput::EditCommand::Cut;

    // The area the on-screen keyboard covers, in framebuffer pixels, which is empty while it is hidden.
    math::Rect2D keyboardFrame{};

    // Whether the device reaches the network, as `NetworkChanged` reports it.
    bool online = false;

    // How short of memory the device is, as `LowMemory` reports it.
    MemoryLevel memoryLevel = MemoryLevel::Warning;

    // The output whose report changed, or that the pointer of the event is over, or 0 for the window of the app. The position of a pointer over an output is in its points.
    std::uint32_t output = 0;

    // Whether the app or a plugin posted the input through `core::Engine::postInput` instead of the platform, so its keys and characters edit the field of the UI that edits also where a native field edits the text, which never hears them.
    bool posted = false;

    // The display that a plugin provides and that received the input, such as the car display of CarPlay, or an empty text for the window of the app. The input of such a display reaches the app with the input of the window, its keys join the keyboard and its pointer keeps positions in the points of its display.
    std::string display{};

    // Returns whether the event is player input: keys, text, mouse buttons, movement and scrolling, the pointer entering or leaving the window, touches, rotary input and the edits of native text fields. Every other event is a fact of the window or the system, which the engine publishes on its event bus.
    [[nodiscard]] bool isInput() const noexcept {
        switch (type) {
        case Type::KeyDown:
        case Type::KeyUp:
        case Type::Character:
        case Type::MouseDown:
        case Type::MouseUp:
        case Type::MouseMove:
        case Type::MouseScroll:
        case Type::MouseEnter:
        case Type::MouseLeave:
        case Type::TouchBegan:
        case Type::TouchMoved:
        case Type::TouchEnded:
        case Type::TouchCancelled:
        case Type::TextEdited:
        case Type::TextAction:
        case Type::TextCommand:
        case Type::TextAutofilled:
        case Type::Rotary:
            return true;
        default:
            return false;
        }
    }

    // Returns whether the event is the pointer of the player: mouse buttons, movement and scrolling, the pointer entering or leaving, and touches.
    [[nodiscard]] bool isPointer() const noexcept {
        switch (type) {
        case Type::MouseDown:
        case Type::MouseUp:
        case Type::MouseMove:
        case Type::MouseScroll:
        case Type::MouseEnter:
        case Type::MouseLeave:
        case Type::TouchBegan:
        case Type::TouchMoved:
        case Type::TouchEnded:
        case Type::TouchCancelled:
            return true;
        default:
            return false;
        }
    }

    // Returns whether the event is the pointer of a display that a plugin provides, which keeps the positions of that display and never moves the pointer of the window.
    [[nodiscard]] bool isPointerOfProvidedDisplay() const noexcept {
        return !display.empty() && isPointer();
    }
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Event::Type> : EnumTable<haylen::platform::Event::Type> {
    static constexpr std::array<Entry, 35> kNames{{
        {"keyDown", Value::KeyDown}, {"keyUp", Value::KeyUp}, {"character", Value::Character}, {"mouseDown", Value::MouseDown}, {"mouseUp", Value::MouseUp}, {"mouseMove", Value::MouseMove}, {"mouseScroll", Value::MouseScroll}, {"mouseEnter", Value::MouseEnter}, {"mouseLeave", Value::MouseLeave}, {"touchBegan", Value::TouchBegan}, {"touchMoved", Value::TouchMoved}, {"touchEnded", Value::TouchEnded}, {"touchCancelled", Value::TouchCancelled}, {"resized", Value::Resized}, {"suspended", Value::Suspended}, {"resumed", Value::Resumed}, {"focusGained", Value::FocusGained}, {"focusLost", Value::FocusLost}, {"quitRequested", Value::QuitRequested}, {"lowMemory", Value::LowMemory}, {"textEdited", Value::TextEdited}, {"textAction", Value::TextAction}, {"keyboardChanged", Value::KeyboardChanged}, {"networkChanged", Value::NetworkChanged}, {"interruptionBegan", Value::InterruptionBegan}, {"interruptionEnded", Value::InterruptionEnded}, {"windowMoved", Value::WindowMoved}, {"displaysChanged", Value::DisplaysChanged}, {"outputChanged", Value::OutputChanged}, {"audioServicesReset", Value::AudioServicesReset}, {"windowAttached", Value::WindowAttached}, {"windowDetached", Value::WindowDetached}, {"textCommand", Value::TextCommand}, {"textAutofilled", Value::TextAutofilled}, {"rotary", Value::Rotary},
    }};
};

template <> struct EnumNames<haylen::platform::Event::ScrollPhase> : EnumTable<haylen::platform::Event::ScrollPhase> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"began", Value::Began}, {"changed", Value::Changed}, {"ended", Value::Ended}, {"momentum", Value::Momentum}}};
};

template <> struct EnumNames<haylen::platform::Event::MemoryLevel> : EnumTable<haylen::platform::Event::MemoryLevel> {
    static constexpr std::array<Entry, 2> kNames{{{"warning", Value::Warning}, {"critical", Value::Critical}}};
};

} // namespace haylen::core
