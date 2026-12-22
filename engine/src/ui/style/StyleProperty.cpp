#include "haylen/ui/style/StyleProperty.hpp"

#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/core/JsonNumber.hpp"
#include "ui/style/StyleReader.hpp"

namespace haylen::ui {

std::vector<StyleProperty> StyleProperty::readAll(const core::Json& declared, std::string_view kind) {
    std::vector<StyleProperty> properties;
    if (declared.is_null()) {
        return properties;
    }

    if (!declared.is_object()) {
        throw std::invalid_argument(std::format("The style properties of the component kind \"{}\" must map the name of each to its initial value, a color or a number, such as {{needle = 'accent', needleWidth = 2}}.", kind));
    }

    for (const auto& [name, value] : declared.items()) {
        if (value.is_number() && std::isfinite(value.get<double>())) {
            properties.push_back({.name = name, .initial = core::JsonNumber::toFloat(value)});
        } else if (const std::optional<Style::Color> color = StyleReader::parseColor(value)) {
            properties.push_back({.name = name, .initial = *color});
        } else {
            throw std::invalid_argument(std::format("The style property \"{}\" of the component kind \"{}\" takes a color or a finite number as its initial value.", name, kind));
        }
    }

    return properties;
}

} // namespace haylen::ui
