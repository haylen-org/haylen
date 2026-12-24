#include "input/EditingKeys.hpp"

#include <array>

#include "haylen/core/EnumNames.hpp"

namespace haylen::input {

std::span<const EditingKeys::KeyBinding> EditingKeys::getSharedBindings() noexcept {
    static constexpr auto kBindings = std::to_array<KeyBinding>({
        {.key = Key::Left, .command = Command::MoveLeft}, {.key = Key::Right, .command = Command::MoveRight}, {.key = Key::Up, .command = Command::MoveUp}, {.key = Key::Down, .command = Command::MoveDown}, {.key = Key::Left, .word = true, .command = Command::MoveWordBackward}, {.key = Key::Right, .word = true, .command = Command::MoveWordForward}, {.key = Key::Home, .command = Command::MoveHome}, {.key = Key::End, .command = Command::MoveEnd}, {.key = Key::PageUp, .command = Command::MovePageUp}, {.key = Key::PageDown, .command = Command::MovePageDown}, {.key = Key::Backspace, .command = Command::DeleteBackward}, {.key = Key::Delete, .command = Command::DeleteForward}, {.key = Key::Backspace, .word = true, .command = Command::DeleteWordBackward}, {.key = Key::Delete, .word = true, .command = Command::DeleteWordForward}, {.key = Key::A, .primary = true, .command = Command::SelectAll}, {.key = Key::C, .primary = true, .command = Command::Copy}, {.key = Key::X, .primary = true, .command = Command::Cut}, {.key = Key::V, .primary = true, .command = Command::Paste}, {.key = Key::Z, .primary = true, .shift = true, .command = Command::Redo}, {.key = Key::Z, .primary = true, .command = Command::Undo},
    });
    return kBindings;
}

std::span<const EditingKeys::KeyBinding> EditingKeys::getAppleBindings() noexcept {
    static constexpr auto kBindings = std::to_array<KeyBinding>({
        {.key = Key::Left, .primary = true, .command = Command::MoveRowLeft},
        {.key = Key::Right, .primary = true, .command = Command::MoveRowRight},
        {.key = Key::Up, .primary = true, .command = Command::MoveDocumentStart},
        {.key = Key::Down, .primary = true, .command = Command::MoveDocumentEnd},
        {.key = Key::Up, .word = true, .command = Command::MoveLineStart},
        {.key = Key::Down, .word = true, .command = Command::MoveLineEnd},
        {.key = Key::Backspace, .primary = true, .command = Command::DeleteLineBackward},
        {.key = Key::A, .control = true, .command = Command::MoveLineStart},
        {.key = Key::E, .control = true, .command = Command::MoveLineEnd},
    });
    return kBindings;
}

std::span<const EditingKeys::KeyBinding> EditingKeys::getStandardBindings() noexcept {
    static constexpr auto kBindings = std::to_array<KeyBinding>({
        {.key = Key::Home, .primary = true, .command = Command::MoveDocumentStart},
        {.key = Key::End, .primary = true, .command = Command::MoveDocumentEnd},
        {.key = Key::Y, .primary = true, .command = Command::Redo},
        {.key = Key::Delete, .shift = true, .command = Command::Cut},
        {.key = Key::Insert, .primary = true, .command = Command::Copy},
        {.key = Key::Insert, .shift = true, .command = Command::Paste},
    });
    return kBindings;
}

std::optional<EditingKeys::Binding> EditingKeys::find(Key key, const KeyModifiers& modifiers, Convention convention) {
    if (convention != Convention::Standard) {
        if (const std::optional<Binding> found = match(key, modifiers, true, convention == Convention::Apple, getAppleBindings())) {
            return found;
        }
    }

    if (convention != Convention::Apple) {
        if (const std::optional<Binding> found = match(key, modifiers, false, false, getStandardBindings())) {
            return found;
        }
    }

    if (convention != Convention::Standard) {
        if (const std::optional<Binding> found = match(key, modifiers, true, false, getSharedBindings())) {
            return found;
        }
    }

    return convention != Convention::Apple ? match(key, modifiers, false, false, getSharedBindings()) : std::nullopt;
}

EditingKeys::Convention EditingKeys::getConvention(platform::SystemInfo::Os os) noexcept {
    switch (os) {
    case platform::SystemInfo::Os::MacOs:
    case platform::SystemInfo::Os::Ios:
    case platform::SystemInfo::Os::IpadOs:
    case platform::SystemInfo::Os::TvOs:
    case platform::SystemInfo::Os::VisionOs:
        return Convention::Apple;
    case platform::SystemInfo::Os::Web:
        return Convention::Browser;
    case platform::SystemInfo::Os::Windows:
    case platform::SystemInfo::Os::Linux:
    case platform::SystemInfo::Os::Android:
    case platform::SystemInfo::Os::Port:
        return Convention::Standard;
    }

    return Convention::Standard;
}

std::optional<EditingKeys::Binding> EditingKeys::fromAction(platform::TextInput::Action value) noexcept {
    using Action = platform::TextInput::Action;
    switch (value) {
    case Action::MoveRowUp:
        return Binding{.command = Command::MoveUp};
    case Action::MoveRowDown:
        return Binding{.command = Command::MoveDown};
    case Action::MoveRowLeft:
        return Binding{.command = Command::MoveRowLeft};
    case Action::MoveRowRight:
        return Binding{.command = Command::MoveRowRight};
    case Action::MoveRowStart:
        return Binding{.command = Command::MoveHome};
    case Action::MoveRowEnd:
        return Binding{.command = Command::MoveEnd};
    case Action::MovePageUp:
        return Binding{.command = Command::MovePageUp};
    case Action::MovePageDown:
        return Binding{.command = Command::MovePageDown};
    case Action::ExtendRowUp:
        return Binding{.command = Command::MoveUp, .extend = true};
    case Action::ExtendRowDown:
        return Binding{.command = Command::MoveDown, .extend = true};
    case Action::ExtendRowLeft:
        return Binding{.command = Command::MoveRowLeft, .extend = true};
    case Action::ExtendRowRight:
        return Binding{.command = Command::MoveRowRight, .extend = true};
    case Action::ExtendRowStart:
        return Binding{.command = Command::MoveHome, .extend = true};
    case Action::ExtendRowEnd:
        return Binding{.command = Command::MoveEnd, .extend = true};
    case Action::ExtendPageUp:
        return Binding{.command = Command::MovePageUp, .extend = true};
    case Action::ExtendPageDown:
        return Binding{.command = Command::MovePageDown, .extend = true};
    case Action::Undo:
        return Binding{.command = Command::Undo};
    case Action::Redo:
        return Binding{.command = Command::Redo};
    case Action::Submit:
    case Action::Next:
    case Action::Cancel:
    case Action::Dismissed:
    case Action::PreviousChoice:
    case Action::NextChoice:
    case Action::Choose:
    case Action::Previous:
        break;
    }

    return std::nullopt;
}

std::optional<platform::TextInput::Action> EditingKeys::toRowMove(const Binding& binding) noexcept {
    for (const auto& [name, action] : core::EnumNames<platform::TextInput::Action>::kNames) {
        const bool moves = action != platform::TextInput::Action::Undo && action != platform::TextInput::Action::Redo;
        if (moves && fromAction(action) == binding) {
            return action;
        }
    }

    return std::nullopt;
}

bool EditingKeys::isNativeKey(Key key) noexcept {
    switch (key) {
    case Key::Backspace:
    case Key::Delete:
    case Key::Insert:
    case Key::Enter:
    case Key::KeypadEnter:
    case Key::Tab:
    case Key::Escape:
    case Key::Left:
    case Key::Right:
    case Key::Up:
    case Key::Down:
    case Key::Home:
    case Key::End:
    case Key::PageUp:
    case Key::PageDown:
        return true;
    default:
        return isTypingKey(key);
    }
}

// The codes of the keys that type characters stand together, from the space to the keys beyond a layout of the United States, and those of the keypad end with its equal sign.
bool EditingKeys::isTypingKey(Key key) noexcept {
    return (key >= Key::Space && key <= Key::World2) || (key >= Key::Keypad0 && key <= Key::KeypadEqual);
}

bool EditingKeys::types(Key key, const KeyModifiers& modifiers) noexcept {
    return isTypingKey(key) && !modifiers.super && modifiers.control == modifiers.alt;
}

// On Apple platforms `primary` is Command and `word` is Option, and elsewhere both are Control. A binding takes exactly its modifiers, besides Shift, which extends the selection of a key that moves the caret.
std::optional<EditingKeys::Binding> EditingKeys::match(Key key, const KeyModifiers& held, bool apple, bool control, std::span<const KeyBinding> table) {
    for (const KeyBinding& entry : table) {
        if (entry.key != key || (entry.shift && !held.shift) || (entry.control && !control)) {
            continue;
        }

        const bool super = apple && entry.primary;
        const bool alt = apple && entry.word;
        const bool controlled = entry.control || (!apple && (entry.primary || entry.word));
        if (held.super != super || held.alt != alt || held.control != controlled) {
            continue;
        }

        const bool moves = entry.command <= Command::MoveDocumentEnd;
        return Binding{.command = entry.command, .extend = moves && held.shift};
    }

    return std::nullopt;
}

} // namespace haylen::input
