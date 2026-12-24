#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/TextInput.hpp"
#include "text/Editing.hpp"

namespace haylen::input {

// The keys that edit a text where no native field of the platform does, by the conventions of each family of systems.
class EditingKeys final {
  public:
    using Command = text::Editing::Command;

    // The Command and Option keys of Apple platforms, the Control key of the others, and both on a page, whose browser may run on either.
    enum class Convention : std::uint8_t {
        Apple,
        Standard,
        Browser,
    };

    // A command that a key asks for, and whether it extends the selection instead of moving the caret.
    struct Binding {
        Command command = Command::MoveLeft;
        bool extend = false;

        [[nodiscard]] bool operator==(const Binding&) const noexcept = default;
    };

    // The command that a key asks for as it goes down, or nothing when the key edits nothing, such as a letter, which reaches the field as typed text instead.
    [[nodiscard]] static std::optional<Binding> find(Key key, const KeyModifiers& modifiers, Convention convention);

    // Apple platforms edit with the Command and Option keys, a page with the keys of the system its browser runs on, and the other systems with the Control key.
    [[nodiscard]] static Convention getConvention(platform::SystemInfo::Os os) noexcept;

    // Returns whether a native field takes the key, as one that types, that edits or leaves the field or that is the letter of a shortcut such as copy, paste and undo, so the key never reaches the app while the field edits.
    [[nodiscard]] static bool isNativeKey(Key key) noexcept;

    // Returns whether the key types a character, whose text arrives beside the key.
    [[nodiscard]] static bool isTypingKey(Key key) noexcept;

    // Returns whether the key types with the modifiers that are down, while one held with a modifier of a shortcut stays with the app. Control and Alt together are the AltGr of many layouts, which types.
    [[nodiscard]] static bool types(Key key, const KeyModifiers& modifiers) noexcept;

    // The command of an action that a native field leaves to the editor, a move between the rows of the text, an undo or a redo, or nothing for every other action.
    [[nodiscard]] static std::optional<Binding> fromAction(platform::TextInput::Action action) noexcept;

    // The action with which a native field reports a move between the rows of the text, or nothing for every other command.
    [[nodiscard]] static std::optional<platform::TextInput::Action> toRowMove(const Binding& binding) noexcept;

  private:
    // A key and the modifiers it is bound with: `primary`, which is Command on Apple platforms and Control elsewhere, `word`, which is Option on Apple platforms and Control elsewhere, the Control key itself, and Shift when it is part of the binding. Shift on a key that moves the caret extends the selection instead.
    struct KeyBinding {
        Key key = Key::Unknown;
        bool primary = false;
        bool word = false;
        bool control = false;
        bool shift = false;
        Command command = Command::MoveLeft;
    };

    // The bindings that every convention shares, then those of Apple platforms and those of the others. A binding with Shift comes before the same key without it. The tables live in functions, where the type of their bindings is complete.
    [[nodiscard]] static std::span<const KeyBinding> getSharedBindings() noexcept;
    [[nodiscard]] static std::span<const KeyBinding> getAppleBindings() noexcept;
    [[nodiscard]] static std::span<const KeyBinding> getStandardBindings() noexcept;

    // Finds the binding of a key in a table, with the keys that stand for `primary` and `word` on Apple platforms or elsewhere. The bindings of the Control key of Apple platforms count only where `control` lets them, since a page may run on another system, where Control is the primary key.
    [[nodiscard]] static std::optional<Binding> match(Key key, const KeyModifiers& held, bool apple, bool control, std::span<const KeyBinding> table);
};

} // namespace haylen::input
