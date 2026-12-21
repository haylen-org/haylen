#pragma once

#include <array>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/input/Key.hpp"

namespace haylen::platform::worker {

// The keys of the engine by the `code` of the keyboard events of the browser, which names a key by its place on a US keyboard whatever the layout, as the engine names keys.
class Keys final : public core::EnumTable<input::Key, Keys> {
  public:
    // Browsers name the key between the left shift and Z of keyboards of the ISO layout `IntlBackslash`, and the keys of the system `MetaLeft` and `MetaRight`.
    static constexpr std::array<Entry, 118> kNames{{
        {"KeyA", Value::A}, {"KeyB", Value::B}, {"KeyC", Value::C}, {"KeyD", Value::D}, {"KeyE", Value::E}, {"KeyF", Value::F}, {"KeyG", Value::G}, {"KeyH", Value::H}, {"KeyI", Value::I}, {"KeyJ", Value::J}, {"KeyK", Value::K}, {"KeyL", Value::L}, {"KeyM", Value::M}, {"KeyN", Value::N}, {"KeyO", Value::O}, {"KeyP", Value::P}, {"KeyQ", Value::Q}, {"KeyR", Value::R}, {"KeyS", Value::S}, {"KeyT", Value::T}, {"KeyU", Value::U}, {"KeyV", Value::V}, {"KeyW", Value::W}, {"KeyX", Value::X}, {"KeyY", Value::Y}, {"KeyZ", Value::Z}, {"Digit0", Value::Digit0}, {"Digit1", Value::Digit1}, {"Digit2", Value::Digit2}, {"Digit3", Value::Digit3}, {"Digit4", Value::Digit4}, {"Digit5", Value::Digit5}, {"Digit6", Value::Digit6}, {"Digit7", Value::Digit7}, {"Digit8", Value::Digit8}, {"Digit9", Value::Digit9}, {"Space", Value::Space}, {"Quote", Value::Apostrophe}, {"Comma", Value::Comma}, {"Minus", Value::Minus}, {"Period", Value::Period}, {"Slash", Value::Slash}, {"Semicolon", Value::Semicolon}, {"Equal", Value::Equal}, {"BracketLeft", Value::LeftBracket}, {"Backslash", Value::Backslash}, {"BracketRight", Value::RightBracket}, {"Backquote", Value::GraveAccent}, {"IntlBackslash", Value::World2}, {"Escape", Value::Escape}, {"Enter", Value::Enter}, {"Tab", Value::Tab}, {"Backspace", Value::Backspace}, {"Insert", Value::Insert}, {"Delete", Value::Delete}, {"ArrowRight", Value::Right}, {"ArrowLeft", Value::Left}, {"ArrowDown", Value::Down}, {"ArrowUp", Value::Up}, {"PageUp", Value::PageUp}, {"PageDown", Value::PageDown}, {"Home", Value::Home}, {"End", Value::End}, {"CapsLock", Value::CapsLock}, {"ScrollLock", Value::ScrollLock}, {"NumLock", Value::NumLock}, {"PrintScreen", Value::PrintScreen}, {"Pause", Value::Pause}, {"F1", Value::F1}, {"F2", Value::F2}, {"F3", Value::F3}, {"F4", Value::F4}, {"F5", Value::F5}, {"F6", Value::F6}, {"F7", Value::F7}, {"F8", Value::F8}, {"F9", Value::F9}, {"F10", Value::F10}, {"F11", Value::F11}, {"F12", Value::F12}, {"F13", Value::F13}, {"F14", Value::F14}, {"F15", Value::F15}, {"F16", Value::F16}, {"F17", Value::F17}, {"F18", Value::F18}, {"F19", Value::F19}, {"F20", Value::F20}, {"F21", Value::F21}, {"F22", Value::F22}, {"F23", Value::F23}, {"F24", Value::F24}, {"Numpad0", Value::Keypad0}, {"Numpad1", Value::Keypad1}, {"Numpad2", Value::Keypad2}, {"Numpad3", Value::Keypad3}, {"Numpad4", Value::Keypad4}, {"Numpad5", Value::Keypad5}, {"Numpad6", Value::Keypad6}, {"Numpad7", Value::Keypad7}, {"Numpad8", Value::Keypad8}, {"Numpad9", Value::Keypad9}, {"NumpadDecimal", Value::KeypadDecimal}, {"NumpadDivide", Value::KeypadDivide}, {"NumpadMultiply", Value::KeypadMultiply}, {"NumpadSubtract", Value::KeypadSubtract}, {"NumpadAdd", Value::KeypadAdd}, {"NumpadEnter", Value::KeypadEnter}, {"NumpadEqual", Value::KeypadEqual}, {"ShiftLeft", Value::LeftShift}, {"ControlLeft", Value::LeftControl}, {"AltLeft", Value::LeftAlt}, {"MetaLeft", Value::LeftSuper}, {"ShiftRight", Value::RightShift}, {"ControlRight", Value::RightControl}, {"AltRight", Value::RightAlt}, {"MetaRight", Value::RightSuper}, {"ContextMenu", Value::Menu},
    }};

    // Returns the key of a code, or `Key::Unknown` for a code that names no key of the engine, such as a media key.
    [[nodiscard]] static input::Key fromCode(std::string_view code) noexcept;
};

} // namespace haylen::platform::worker
