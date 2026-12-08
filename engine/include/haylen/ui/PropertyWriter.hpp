#pragma once

#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/ui/TextValue.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// Writes the current value of a property in the form that `PropertyReader` reads, so what a node holds reads back as the same value, such as the properties that `gui:get` returns.
class PropertyWriter final {
  public:
    [[nodiscard]] static core::Json toJson(bool value);
    [[nodiscard]] static core::Json toJson(const std::string& value);
    [[nodiscard]] static core::Json toJson(float value);
    [[nodiscard]] static core::Json toJson(double value);
    [[nodiscard]] static core::Json toJson(int value);
    [[nodiscard]] static core::Json toJson(const math::Color& value);
    [[nodiscard]] static core::Json toJson(const TextValue& value);

    // Writes the sides as `{top, right, bottom, left}`.
    [[nodiscard]] static core::Json toJson(const math::Insets& value);
    [[nodiscard]] static core::Json toJson(const text::Gradient& value);
    [[nodiscard]] static core::Json toJson(Theme::Color value);

    // Writes the name of a value among the names of a choice.
    template <typename T> [[nodiscard]] static core::Json toChoice(const T& value, std::span<const std::pair<std::string_view, T>> choices) {
        for (const auto& [name, choice] : choices) {
            if (choice == value) {
                return std::string(name);
            }
        }

        return nullptr;
    }
};

} // namespace haylen::ui
