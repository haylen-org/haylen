#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

namespace haylen::ui {

// A text of an editor that is no value yet, such as one that the person is still typing, with the sentence that says what the editor takes. The row keeps the text and shows the sentence, and the property keeps its last value.
class UnfinishedValue final : public std::invalid_argument {
  public:
    using std::invalid_argument::invalid_argument;

    // The field of a row that holds the sentence about the text of another field, which the template of an editor shows while the field with `Shown` after it is true.
    [[nodiscard]] static std::string getProblemField(std::string_view field) {
        return std::string(field) + "Problem";
    }
};

} // namespace haylen::ui
