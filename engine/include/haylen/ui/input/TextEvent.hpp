#pragma once

#include <cstdint>

#include "haylen/platform/TextInput.hpp"

namespace haylen::ui {

// Text as the layers of the UI hear it: a character that a key typed, an edit of a native text field, an action of its return key, such as submit, or a command of the edit menu of the system.
struct TextEvent {
    enum class Kind : std::uint8_t {
        Character,
        Edit,
        Action,
        Autofill,
        Command,
    };

    Kind kind = Kind::Character;
    char32_t character = 0;

    // Whether the app or a plugin posted the character instead of the platform, so it types into the field that edits also where a native field edits the text.
    bool posted = false;

    // The edit of a native text field, for an action or a command the field it belongs to in `edit.field`, and for an autofill the field and the whole value that the system filled into it.
    platform::TextInput::Edit edit{};
    platform::TextInput::Action action = platform::TextInput::Action::Submit;
    platform::TextInput::EditCommand command = platform::TextInput::EditCommand::Cut;
};

} // namespace haylen::ui
