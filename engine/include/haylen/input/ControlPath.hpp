#pragma once

#include <string_view>

namespace haylen::input {

// A path of the input that names a control of a layout of devices, such as `<wheel>/steer`.
struct ControlPath {
    std::string_view layout;
    std::string_view control;

    // Reads a path of the form `<layout>/control`. Throws `std::invalid_argument` for any other form.
    [[nodiscard]] static ControlPath parse(std::string_view path);

    // Whether the text is a path of the form `<layout>/control` whose layout and control are names.
    [[nodiscard]] static bool isPath(std::string_view text) noexcept;

    // Whether a name of a layout or a control is a word in camel case, letters and digits that start with a lowercase letter.
    [[nodiscard]] static bool isName(std::string_view name) noexcept;
};

} // namespace haylen::input
