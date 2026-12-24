#pragma once

#include <optional>

#include "haylen/platform/TextInput.hpp"

namespace haylen::input {

// What a text field did with an input: whether it took it, and what the owner of the field hears for it, an edit, an action or nothing.
struct FieldAnswer {
    bool taken = false;
    std::optional<platform::TextInput::Edit> edit{};
    std::optional<platform::TextInput::Action> action{};
};

} // namespace haylen::input
