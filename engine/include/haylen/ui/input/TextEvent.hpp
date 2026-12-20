#pragma once

#include <cstdint>

#include "haylen/platform/TextInput.hpp"

namespace haylen::ui {

// Text as the layers of the UI hear it: a character that a key typed, an edit of a native text field, or an action of its return key, such as submit.
struct TextEvent {
    enum class Kind : std::uint8_t {
        Character,
        Edit,
        Action,
        Autofill,
    };

    Kind kind = Kind::Character;
    char32_t character = 0;

    // The edit of a native text field, for an action the field it belongs to in `edit.field`, and for an autofill the field and the whole value that the system filled into it.
    platform::TextInput::Edit edit{};
    platform::TextInput::Action action = platform::TextInput::Action::Submit;
};

} // namespace haylen::ui
