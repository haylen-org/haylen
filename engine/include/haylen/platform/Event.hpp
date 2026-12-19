#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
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

    static constexpr std::array<std::pair<std::string_view, Type>, 34> kTypeNames{{
        {"keyDown", Type::KeyDown}, {"keyUp", Type::KeyUp}, {"character", Type::Character}, {"mouseDown", Type::MouseDown}, {"mouseUp", Type::MouseUp}, {"mouseMove", Type::MouseMove}, {"mouseScroll", Type::MouseScroll}, {"mouseEnter", Type::MouseEnter}, {"mouseLeave", Type::MouseLeave}, {"touchBegan", Type::TouchBegan}, {"touchMoved", Type::TouchMoved}, {"touchEnded", Type::TouchEnded}, {"touchCancelled", Type::TouchCancelled}, {"resized", Type::Resized}, {"suspended", Type::Suspended}, {"resumed", Type::Resumed}, {"focusGained", Type::FocusGained}, {"focusLost", Type::FocusLost}, {"quitRequested", Type::QuitRequested}, {"lowMemory", Type::LowMemory}, {"textEdited", Type::TextEdited}, {"textAction", Type::TextAction}, {"keyboardChanged", Type::KeyboardChanged}, {"networkChanged", Type::NetworkChanged}, {"interruptionBegan", Type::InterruptionBegan}, {"interruptionEnded", Type::InterruptionEnded}, {"windowMoved", Type::WindowMoved}, {"displaysChanged", Type::DisplaysChanged}, {"outputChanged", Type::OutputChanged}, {"audioServicesReset", Type::AudioServicesReset}, {"windowAttached", Type::WindowAttached}, {"windowDetached", Type::WindowDetached}, {"textCommand", Type::TextCommand}, {"textAutofilled", Type::TextAutofilled},
    }};

    static constexpr std::array<std::pair<std::string_view, MemoryLevel>, 2> kMemoryLevelNames{{{"warning", MemoryLevel::Warning}, {"critical", MemoryLevel::Critical}}};

    static constexpr std::size_t kMaxTouchPoints = 10;

    Type type = Type::KeyDown;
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
    math::Vec2 position{};
    math::Vec2 delta{};
    // A scroll moves by the points of the screen that a precise device, such as a trackpad, reports when `preciseScroll` is set, and by steps of a wheel otherwise, with positive values for scrolling up and to the left.
    math::Vec2 scroll{};
    bool preciseScroll = false;
    ScrollPhase scrollPhase = ScrollPhase::None;
    std::array<TouchPoint, kMaxTouchPoints> touches{};
    std::size_t touchCount = 0;

    // A native text field reports its edits in `textEdit`, its actions in `textAction` and the commands of the edit menu of the system in `textCommand` for the field in `textEdit.field`, and a value that the system fills into a field of a form in `textEdit.text`.
    TextInput::Edit textEdit{};
    TextInput::Action textAction = TextInput::Action::Submit;
    TextInput::EditCommand textCommand = TextInput::EditCommand::Cut;

    // The area the on-screen keyboard covers, in framebuffer pixels, which is empty while it is hidden.
    math::Rect keyboardFrame{};

    // Whether the device reaches the network, as `NetworkChanged` reports it.
    bool online = false;

    // How short of memory the device is, as `LowMemory` reports it.
    MemoryLevel memoryLevel = MemoryLevel::Warning;

    // The output whose report changed, or that the pointer of the event is over, or 0 for the window of the app. The position of a pointer over an output is in its points.
    std::uint32_t output = 0;

    // The display that a plugin provides and that received the input, such as the car display of CarPlay, or an empty text for the window of the app. The input of such a display reaches the app with the input of the window, its keys join the keyboard and its pointer keeps positions in the points of its display.
    std::string display{};

    [[nodiscard]] static std::string_view memoryLevelName(MemoryLevel value) noexcept {
        return std::ranges::find(kMemoryLevelNames, value, &std::pair<std::string_view, MemoryLevel>::second)->first;
    }
    [[nodiscard]] static std::optional<MemoryLevel> memoryLevelFromName(std::string_view name) noexcept {
        const auto found = std::ranges::find(kMemoryLevelNames, name, &std::pair<std::string_view, MemoryLevel>::first);
        return found != kMemoryLevelNames.end() ? std::optional(found->second) : std::nullopt;
    }

    // Returns whether the event is player input: keys, text, mouse buttons, movement and scrolling, the pointer entering or leaving the window, touches and the edits of native text fields. Every other event is a fact of the window or the system, which the engine publishes on its event bus.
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

template <> struct EnumNames<platform::Event::MemoryLevel> {
    static std::optional<platform::Event::MemoryLevel> fromName(std::string_view name) {
        return platform::Event::memoryLevelFromName(name);
    }
    static std::string_view name(platform::Event::MemoryLevel value) {
        return platform::Event::memoryLevelName(value);
    }
};

} // namespace haylen::core
