#pragma once

#include <optional>
#include <string>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/Style.hpp"

namespace haylen::ui {

// The text of a node or of a part: its color, its font, a theme font role such as `title` or a font family that the UI registered, its size in UI units, which the text scale multiplies, and whether it is bold or italic. The nodes inside a node take every value it sets that they do not set themselves.
struct TextStyle {
    std::optional<Style::Color> color;
    std::optional<std::string> font;
    std::optional<float> size;
    std::optional<bool> bold;
    std::optional<bool> italic;

    // Sets every value that the other text sets.
    void apply(const TextStyle& over);

    // Whether the text sets a value that changes its size, which lays the node out again.
    [[nodiscard]] bool hasLayoutValues() const noexcept {
        return font.has_value() || size.has_value() || bold.has_value() || italic.has_value();
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return !color && !hasLayoutValues();
    }

    static void describe(core::TypeBuilder<TextStyle>& type) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        type.name("TextStyle");
        type.field<&TextStyle::font>("font", {.flags = inspected});
        type.field<&TextStyle::size>("size", {.flags = inspected});
        type.field<&TextStyle::bold>("bold", {.flags = inspected});
        type.field<&TextStyle::italic>("italic", {.flags = inspected});
    }

    friend bool operator==(const TextStyle&, const TextStyle&) = default;
};

} // namespace haylen::ui
