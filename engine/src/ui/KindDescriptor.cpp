#include "haylen/ui/KindDescriptor.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/motion/Transition.hpp"

namespace haylen::ui {

KindDescriptor::Property::Property(std::string propertyName, Options propertyOptions, Reader propertyReader, Writer propertyWriter, const void* propertyContext) : name(std::move(propertyName)), options(std::move(propertyOptions)), readValue(propertyReader), writeValue(propertyWriter), context(propertyContext) {}

KindDescriptor::KindDescriptor(std::string kindName, const KindDescriptor* baseKind) : name(std::move(kindName)), base(baseKind) {}

const KindDescriptor::Property* KindDescriptor::findProperty(std::string_view propertyName) const noexcept {
    for (const KindDescriptor* level = this; level != nullptr; level = level->base) {
        for (const Property& property : level->properties) {
            if (property.getName() == propertyName) {
                return &property;
            }
        }
    }

    return nullptr;
}

bool KindDescriptor::hasEvent(std::string_view event) const noexcept {
    return std::ranges::find(eventNames, event) != eventNames.end() || (base != nullptr && base->hasEvent(event));
}

std::optional<std::size_t> KindDescriptor::findStyleProperty(std::string_view propertyName) const noexcept {
    const auto found = std::ranges::find(styleProperties, propertyName, &StyleProperty::name);
    return found != styleProperties.end() ? std::optional(static_cast<std::size_t>(found - styleProperties.begin())) : std::nullopt;
}

std::span<const std::string> KindDescriptor::getOwnParts() const noexcept {
    return std::span(parts).subspan(base != nullptr ? base->parts.size() : 0);
}

bool KindDescriptor::declares(std::span<const std::string> ownParts, std::span<const std::string> ownStates, std::span<const StyleProperty> ownProperties) const noexcept {
    // clang-format off
    const auto isSame = [](const StyleProperty& held, const StyleProperty& given) {
        return held.name == given.name && held.isColor() == given.isColor();
    };
    // clang-format on
    return std::ranges::equal(getOwnParts(), ownParts) && std::ranges::equal(states, ownStates) && std::ranges::equal(styleProperties, ownProperties, isSame);
}

// A style property shares the tables of the parts in what a script paints with, so no part takes its name, and it shares the names of the transitions of a style with the values that every style moves, so it takes none of theirs.
void KindDescriptor::checkStyleProperties() const {
    for (std::size_t index = 0; index < styleProperties.size(); ++index) {
        const std::string& property = styleProperties[index].name;
        const bool named = !property.empty() && std::islower(static_cast<unsigned char>(property.front())) != 0 && std::ranges::all_of(property, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0; });
        if (!named) {
            throw std::invalid_argument(std::format("The style property \"{}\" of the component kind \"{}\" needs a name of letters and digits that starts with a lowercase letter, such as \"needleColor\".", property, name));
        }

        if (std::ranges::find(styleProperties.begin(), styleProperties.begin() + static_cast<std::ptrdiff_t>(index), property, &StyleProperty::name) != styleProperties.begin() + static_cast<std::ptrdiff_t>(index)) {
            throw std::invalid_argument(std::format("The component kind \"{}\" declares the style property \"{}\" twice.", name, property));
        }

        if (std::ranges::find(parts, property) != parts.end()) {
            throw std::invalid_argument(std::format("The style property \"{}\" of the component kind \"{}\" has the name of a part of the kind. Give it another name.", property, name));
        }

        if (core::EnumNames<Transition::Property>::fromName(property)) {
            throw std::invalid_argument(std::format("The style property \"{}\" of the component kind \"{}\" has the name of a value that every style moves, which its transitions name. Give it another name.", property, name));
        }
    }
}

void KindDescriptor::read(PropertyReader& reader, Component& component) const {
    if (base != nullptr) {
        base->read(reader, component);
    }

    for (const Property& property : properties) {
        property.read(reader, component);
    }
}

core::Json KindDescriptor::write(const Component& component) const {
    core::Json values = base != nullptr ? base->write(component) : core::Json::object();
    for (const Property& property : properties) {
        property.write(component, values);
    }

    return values;
}

core::Json KindDescriptor::writeSettings(const Component& component) const {
    core::Json values = base != nullptr ? base->writeSettings(component) : core::Json::object();
    for (const Property& property : properties) {
        if (!property.getOptions().readOnly) {
            property.write(component, values);
        }
    }

    return values;
}

void KindDescriptor::writePlayerValues(const Component& component, core::Json& values) const {
    for (const KindDescriptor* level = this; level != nullptr; level = level->base) {
        for (const Property& property : level->properties) {
            if (property.getOptions().player) {
                property.write(component, values);
            }
        }
    }
}

} // namespace haylen::ui
