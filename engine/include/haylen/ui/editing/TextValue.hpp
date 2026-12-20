#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::ui {

// Text a component shows: a literal, or a localization key with arguments that is translated whenever it is drawn, so a language change shows at once. A literal holds no arguments.
struct TextValue {
    std::string literal;
    std::string key{};
    core::Json arguments{};

    // Reads text, a number or a translation such as `{key = 'menu.play'}`, naming the property as `context` in errors.
    [[nodiscard]] static TextValue fromJson(const core::Json& value, std::string_view context);

    // Reads the same values into a text that exists, keeping the storage of its strings, so reading text after text allocates nothing once the strings have room.
    static void read(const core::Json& value, std::string_view context, TextValue& out);

    [[nodiscard]] bool isEmpty() const noexcept {
        return literal.empty() && key.empty();
    }

  private:
    static void formatNumber(const core::Json& value, std::string& out);
};

} // namespace haylen::ui
