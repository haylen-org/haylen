#include "haylen/2d/tiled/Properties.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/core/JsonValidator.hpp"

namespace haylen::tiled {

const Property* Properties::find(std::string_view name) const noexcept {
    const auto found = std::find_if(items.begin(), items.end(), [name](const Property& property) { return property.name == name; });
    return found == items.end() ? nullptr : &*found;
}

bool Properties::getBool(std::string_view name, bool fallback) const {
    const Property* property = find(name);
    if (property == nullptr) {
        return fallback;
    }

    if (!property->value.is_boolean()) {
        failKind(*property, "true or false");
    }

    return property->value.get<bool>();
}

double Properties::getNumber(std::string_view name, double fallback) const {
    const Property* property = find(name);
    if (property == nullptr) {
        return fallback;
    }

    if (!property->value.is_number()) {
        failKind(*property, "a number");
    }

    return property->value.get<double>();
}

std::string Properties::getString(std::string_view name, std::string_view fallback) const {
    const Property* property = find(name);
    if (property == nullptr) {
        return std::string(fallback);
    }

    if (!property->value.is_string()) {
        failKind(*property, "a text");
    }

    return property->value.get<std::string>();
}

void Properties::failKind(const Property& property, std::string_view needs) {
    throw std::invalid_argument("The Tiled property \"" + property.name + "\" needs " + std::string(needs) + ", not " + core::JsonValidator::quote(property.value) + ".");
}

Properties Properties::merged(const Properties& overrides) const {
    std::vector<Property> result = items;
    for (const Property& property : overrides.getItems()) {
        const auto found = std::find_if(result.begin(), result.end(), [&property](const Property& item) { return item.name == property.name; });
        if (found != result.end()) {
            *found = property;
        } else {
            result.push_back(property);
        }
    }

    return Properties(std::move(result));
}

} // namespace haylen::tiled
