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
#include "haylen/core/SimilarName.hpp"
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
        if (!isPlainName(property)) {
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

void KindDescriptor::nameEvents(std::vector<std::string> names, const core::TypeDescriptor& eventType) {
    for (std::size_t index = 0; index < names.size(); ++index) {
        const std::string& event = names[index];
        if (!isPlainName(event)) {
            throw std::invalid_argument(std::format("The event \"{}\" of the component kind \"{}\" needs a name of letters and digits that starts with a lowercase letter, such as \"change\".", event, name));
        }

        if (std::ranges::count(names, event) > 1) {
            throw std::invalid_argument(std::format("The component kind \"{}\" names the event \"{}\" twice.", name, event));
        }

        if (base != nullptr && base->hasEvent(event)) {
            throw std::invalid_argument(std::format("The event \"{}\" of the component kind \"{}\" is an event of every node. Give it another name.", event, name));
        }
    }

    namedEvents = std::move(names);
    eventNames.assign(namedEvents.begin(), namedEvents.end());
    events.assign(namedEvents.size(), &eventType);
}

void KindDescriptor::markPlayerProperties(std::span<const std::string> names) {
    for (const std::string& marked : names) {
        const auto found = std::ranges::find(properties, marked, &Property::getName);
        if (found == properties.end()) {
            throw std::invalid_argument(std::format("The component kind \"{}\" has no property \"{}\" that the person changes.{}", name, marked, core::SimilarName::ask(marked, properties, &Property::getName)));
        }

        if (found->options.readOnly) {
            throw std::invalid_argument(std::format("The property \"{}\" of the component kind \"{}\" is read-only, so nothing takes a value of the person into it.", marked, name));
        }

        found->options.player = true;
    }
}

void KindDescriptor::takeEvents(KindDescriptor& fresh) {
    namedEvents = std::move(fresh.namedEvents);
    eventNames.assign(namedEvents.begin(), namedEvents.end());
    events = std::move(fresh.events);
    for (std::size_t index = 0; index < properties.size(); ++index) {
        properties[index].options.player = fresh.properties[index].options.player;
    }
}

bool KindDescriptor::isPlainName(std::string_view value) noexcept {
    return !value.empty() && std::islower(static_cast<unsigned char>(value.front())) != 0 && std::ranges::all_of(value, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0; });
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
