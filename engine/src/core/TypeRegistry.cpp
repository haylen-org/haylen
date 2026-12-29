#include "haylen/core/TypeRegistry.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/BuiltInName.hpp"

namespace haylen::core {

const TypeDescriptor& TypeRegistry::add(TypeDescriptor::Definition definition) {
    requireTypeName(definition.name);
    const bool scripted = definition.origin == TypeDescriptor::Origin::Script;
    if ((scripted ? byScriptName : byName).contains(definition.name)) {
        throw std::invalid_argument(std::format("The type \"{}\" is registered already.", definition.name));
    }

    if (definition.type != nullptr && byType.contains(std::type_index(*definition.type))) {
        throw std::invalid_argument(std::format("The C++ type of \"{}\" is registered already under another name.", definition.name));
    }

    // A type and its base must agree on how a pointer turns into the base, so a definition names both or neither.
    const TypeDescriptor* base = nullptr;
    if (definition.base != nullptr) {
        base = find(*definition.base);
        if (base == nullptr || definition.upcast == nullptr || definition.constUpcast == nullptr) {
            throw std::invalid_argument(std::format("The base of \"{}\" is not registered. Register a base before the types that derive from it.", definition.name));
        }

        if (base->getCategory() != definition.category) {
            throw std::invalid_argument(std::format("The type \"{}\" and its base \"{}\" are of different categories.", definition.name, base->getName()));
        }
    }

    requireUniqueMembers(definition, base);
    if (descriptors.size() >= std::numeric_limits<TypeDescriptor::Id>::max()) {
        throw std::length_error("The type registry holds as many types as it can.");
    }

    const auto id = static_cast<TypeDescriptor::Id>(descriptors.size());
    const std::type_info* type = definition.type;
    auto descriptor = std::make_unique<TypeDescriptor>(id, std::move(definition), base);
    const TypeDescriptor& added = *descriptor;
    descriptors.push_back(std::move(descriptor));

    (scripted ? byScriptName : byName).emplace(added.getName(), &added);
    if (type != nullptr) {
        byType.emplace(std::type_index(*type), &added);
    }

    if (added.getCategory() == TypeDescriptor::Category::Event) {
        (scripted ? byScriptEventName : byEventName).emplace(added.getEventName(), &added);
    }

    return added;
}

const TypeDescriptor* TypeRegistry::find(const std::type_info& type) const noexcept {
    const auto found = byType.find(std::type_index(type));
    return found != byType.end() ? found->second : nullptr;
}

const TypeDescriptor& TypeRegistry::get(const std::type_info& type) const {
    const TypeDescriptor* found = find(type);
    if (found == nullptr) {
        throw std::logic_error("A type was used before it was registered. Register every type in the start of the plugin or the application that owns it.");
    }

    return *found;
}

const TypeDescriptor* TypeRegistry::find(std::string_view name) const noexcept {
    const TypeDescriptor* found = findNamed(byName, name);
    return found != nullptr ? found : findScripted(name);
}

const TypeDescriptor* TypeRegistry::findScripted(std::string_view name) const noexcept {
    return findNamed(byScriptName, name);
}

const TypeDescriptor* TypeRegistry::findNamed(const Names& names, std::string_view name) noexcept {
    const auto found = names.find(name);
    return found != names.end() ? found->second : nullptr;
}

const TypeDescriptor* TypeRegistry::findEvent(std::string_view eventName) const noexcept {
    if (const std::optional<std::string_view> full = BuiltInName::read(eventName)) {
        return findNamed(byEventName, *full);
    }

    const TypeDescriptor* scripted = findNamed(byScriptEventName, eventName);
    return scripted != nullptr ? scripted : findNamed(byEventName, eventName);
}

const TypeDescriptor& TypeRegistry::at(TypeDescriptor::Id id) const {
    if (id >= descriptors.size()) {
        throw std::out_of_range(std::format("No type has the id {}.", id));
    }

    return *descriptors[id];
}

Variant::Object TypeRegistry::resolve(const Variant::Object& object) const {
    const TypeDescriptor* found = nullptr;
    if (object.typeId) {
        found = *object.typeId < descriptors.size() ? descriptors[*object.typeId].get() : nullptr;
    } else if (object.type != nullptr) {
        found = find(*object.type);
    }

    if (found == nullptr) {
        throw std::invalid_argument("The object is of no type that the type registry holds. Register its type before a value refers to it.");
    }

    return {.type = found->getType(), .pointer = object.pointer, .typeId = found->getId()};
}

// The name of a type is the name of its C++ class, which also names its Lua type, so it starts with an uppercase letter and holds only letters and digits. The type of a plugin puts the id of its plugin and a dot in front of it, such as `maps.MapView`, so the types of two plugins never meet.
void TypeRegistry::requireTypeName(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    const std::string_view plugin = dot == std::string::npos ? std::string_view() : std::string_view(name).substr(0, dot);
    const std::string_view type = dot == std::string::npos ? std::string_view(name) : std::string_view(name).substr(dot + 1);

    const auto alphanumeric = [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0; };
    const auto pluginLetter = [](char letter) { return std::islower(static_cast<unsigned char>(letter)) != 0 || std::isdigit(static_cast<unsigned char>(letter)) != 0 || letter == '-'; };
    const bool validType = !type.empty() && std::isupper(static_cast<unsigned char>(type.front())) != 0 && std::ranges::all_of(type, alphanumeric);
    const bool validPlugin = dot == std::string::npos || (!plugin.empty() && std::islower(static_cast<unsigned char>(plugin.front())) != 0 && std::ranges::all_of(plugin, pluginLetter));
    if (!validType || !validPlugin) {
        throw std::invalid_argument(std::format("The name \"{}\" is not the name of a type. Name a type after its C++ class, such as \"Camera2D\", with the id of its plugin and a dot in front for the type of a plugin, such as \"maps.MapView\".", name));
    }
}

void TypeRegistry::requireUniqueMembers(const TypeDescriptor::Definition& definition, const TypeDescriptor* base) {
    std::set<std::string_view> properties;
    for (const TypeDescriptor::Property& property : definition.properties) {
        if (!properties.insert(property.getName()).second || (base != nullptr && base->findProperty(property.getName()) != nullptr)) {
            throw std::invalid_argument(std::format("The type \"{}\" or one of its bases declares the property \"{}\" twice.", definition.name, property.getName()));
        }
    }

    std::set<std::string_view> methods;
    for (const TypeDescriptor::Method& method : definition.methods) {
        if (!methods.insert(method.getName()).second || (base != nullptr && base->findMethod(method.getName()) != nullptr)) {
            throw std::invalid_argument(std::format("The type \"{}\" or one of its bases declares the method \"{}\" twice.", definition.name, method.getName()));
        }
    }
}

} // namespace haylen::core
