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
    };

    Kind kind = Kind::Character;
    char32_t character = 0;

    // The edit of a native text field, and for an action the field it belongs to in `edit.field`.
    platform::TextInput::Edit edit{};
    platform::TextInput::Action action = platform::TextInput::Action::Submit;
};

} // namespace haylen::ui
