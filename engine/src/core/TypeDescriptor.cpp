#include "haylen/core/TypeDescriptor.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/core/SimilarName.hpp"
#include "haylen/core/VariantMath.hpp"

namespace haylen::core {

TypeDescriptor::Property::Property(std::string propertyName, Access propertyAccess, PropertyOptions propertyOptions) : name(std::move(propertyName)), access(propertyAccess), options(std::move(propertyOptions)) {
    if (access.reader == nullptr) {
        throw std::invalid_argument(std::format("The property \"{}\" needs a reader.", name));
    }

    // A tween writes the values between the ends of a property, which only a writable value that is never empty and whose kind has values between them holds.
    const bool travels = access.writer != nullptr && !access.nullable && access.enumName == nullptr && VariantMath::isAnimatable(access.kind);
    if (options.flags.animate && !travels) {
        throw std::invalid_argument(std::format("The property \"{}\" cannot be marked to animate. Only a property with a setter that always holds a number, an integer that is not an enum, a vector, a rotation, a color or a text animates.", name));
    }

    if (!options.choices.empty() && access.kind != Variant::Kind::String) {
        throw std::invalid_argument(std::format("The property \"{}\" cannot have choices. Only a property that holds a text has them.", name));
    }

    if (options.defaultValue) {
        options.defaultValue = checkDefault(*options.defaultValue);
    }
}

// A default is a value that the property holds, so it takes the kind of the property, null only for a nullable property, the name of a value of an enum and a number inside the range, and it keeps the form that a read of the property gives.
Variant TypeDescriptor::Property::checkDefault(const Variant& value) const {
    const Variant::Kind given = value.getKind();
    if (given == Variant::Kind::Null && access.nullable) {
        return value;
    }

    if (isEnum() && given == Variant::Kind::String) {
        const std::optional<std::int64_t> found = findEnumValue(value.getString());
        if (!found) {
            throw std::invalid_argument(std::format("The default value \"{}\" of the property \"{}\" names no value of its enum.", value.getString(), name));
        }

        return Variant::fromInteger(*found);
    }

    const bool number = access.kind == Variant::Kind::Number && given == Variant::Kind::Integer;
    if (given != access.kind && !number) {
        throw std::invalid_argument(std::format("The default value of the property \"{}\" holds a value of the kind \"{}\", and the property holds values of the kind \"{}\".", name, EnumNames<Variant::Kind>::name(given), EnumNames<Variant::Kind>::name(access.kind)));
    }

    if (isEnum() && getEnumName(value.getInteger()).empty()) {
        throw std::invalid_argument(std::format("The default value {} of the property \"{}\" is no value of its enum.", value.getInteger(), name));
    }

    if (given == Variant::Kind::String && !isChoice(value.getString())) {
        throw std::invalid_argument(std::format("The default value \"{}\" of the property \"{}\" is none of its choices.", value.getString(), name));
    }

    const Variant held = number ? Variant::fromNumber(static_cast<double>(value.getInteger())) : value;
    const bool ranged = options.range && (access.kind == Variant::Kind::Number || access.kind == Variant::Kind::Integer);
    const double amount = !ranged ? 0.0 : (access.kind == Variant::Kind::Number ? held.getNumber() : static_cast<double>(held.getInteger()));
    if (ranged && (amount < options.range->min || amount > options.range->max)) {
        throw std::invalid_argument(std::format("The default value {} of the property \"{}\" lies outside its range, from {} to {}.", amount, name, options.range->min, options.range->max));
    }

    return held;
}

std::string_view TypeDescriptor::Property::getEnumName(std::int64_t value) const {
    return access.enumName != nullptr ? access.enumName(value) : std::string_view{};
}

std::optional<std::int64_t> TypeDescriptor::Property::findEnumValue(std::string_view value) const {
    return access.enumValue != nullptr ? access.enumValue(value) : std::nullopt;
}

bool TypeDescriptor::Property::isChoice(std::string_view text) const noexcept {
    return options.choices.empty() || std::ranges::find(options.choices, text) != options.choices.end();
}

void TypeDescriptor::Property::setDefaultValue(const Variant& value) {
    options.defaultValue = checkDefault(value);
}

std::vector<std::string_view> TypeDescriptor::Property::getEnumNames() const {
    std::vector<std::string_view> names;
    for (std::string_view found = getEnumNameAt(0); !found.empty(); found = getEnumNameAt(names.size())) {
        names.push_back(found);
    }

    return names;
}

std::string_view TypeDescriptor::Property::getEnumNameAt(std::size_t index) const {
    return access.enumNameAt != nullptr ? access.enumNameAt(index) : std::string_view();
}

Variant TypeDescriptor::Property::read(const void* object) const {
    return access.reader(access.context, object);
}

void TypeDescriptor::Property::write(void* object, const Variant& value) const {
    if (access.writer == nullptr) {
        throw std::logic_error(std::format("The property \"{}\" of \"{}\" is read-only.", name, owner->getName()));
    }

    access.writer(access.context, object, convert(value));
}

// Scripts and files do not always tell an integer from a number, and they name the values of enums, so a write takes those forms too.
Variant TypeDescriptor::Property::convert(const Variant& value) const {
    const Variant::Kind given = value.getKind();
    const bool empties = access.nullable || access.kind == Variant::Kind::Object;
    if (empties && given == Variant::Kind::Null) {
        return value;
    }

    if (isEnum() && given == Variant::Kind::String) {
        const std::optional<std::int64_t> found = findEnumValue(value.getString());
        if (!found) {
            throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" has no value named \"{}\".", name, owner->getName(), value.getString()));
        }

        return Variant::fromInteger(*found);
    }

    const bool numeric = given == Variant::Kind::Integer || given == Variant::Kind::Number;
    if (access.kind == Variant::Kind::Number && numeric) {
        return Variant::fromNumber(value.getNumber());
    }

    if (access.kind == Variant::Kind::Integer && numeric) {
        try {
            return Variant::fromInteger(value.getInteger());
        } catch (const std::invalid_argument&) {
            throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" takes a whole number.", name, owner->getName()));
        }
    }

    if (given != access.kind) {
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" takes a value of the kind \"{}\", not \"{}\".", name, owner->getName(), core::EnumNames<Variant::Kind>::name(access.kind), core::EnumNames<Variant::Kind>::name(given)));
    }

    if (given == Variant::Kind::String && !isChoice(value.getString())) {
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" has no option \"{}\".{}", name, owner->getName(), value.getString(), SimilarName::ask(value.getString(), options.choices)));
    }

    const bool typed = given == Variant::Kind::Object && access.objectType != nullptr;
    if (typed && (value.getObject().type == nullptr || *value.getObject().type != *access.objectType)) {
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" takes an object of another type.", name, owner->getName()));
    }

    return value;
}

TypeDescriptor::Method::Method(std::string methodName, std::size_t methodArity, Invoker methodInvoker, const void* methodContext) : name(std::move(methodName)), arity(methodArity), invoker(methodInvoker), context(methodContext) {
    if (invoker == nullptr) {
        throw std::invalid_argument(std::format("The method \"{}\" needs an invoker.", name));
    }
}

Variant TypeDescriptor::Method::invoke(void* object, std::span<const Variant> arguments) const {
    if (arguments.size() != arity) {
        throw std::invalid_argument(std::format("The method \"{}\" of \"{}\" takes {} arguments, not {}.", name, owner->getName(), arity, arguments.size()));
    }

    return invoker(context, object, arguments);
}

TypeDescriptor::TypeDescriptor(Id typeId, Definition definition, const TypeDescriptor* baseType) : id(typeId), name(std::move(definition.name)), category(definition.category), origin(definition.origin), type(definition.type), base(baseType), upcast(definition.upcast), constUpcast(definition.constUpcast), validity(definition.validity), context(definition.context), properties(std::move(definition.properties)), methods(std::move(definition.methods)) {
    if (category == Category::Event) {
        // The type of a plugin keeps the id of its plugin in front of its name, as its event name does, such as `maps.regionChanged`.
        eventName = name;
        const std::size_t last = eventName.rfind('.') + 1;
        eventName[last] = static_cast<char>(std::tolower(static_cast<unsigned char>(eventName[last])));
    }

    for (Property& property : properties) {
        property.owner = this;
    }

    for (Method& method : methods) {
        method.owner = this;
    }
}

const TypeDescriptor::Property* TypeDescriptor::findProperty(std::string_view value) const noexcept {
    for (const TypeDescriptor* current = this; current != nullptr; current = current->base) {
        const auto found = std::ranges::find(current->properties, value, &Property::getName);
        if (found != current->properties.end()) {
            return &*found;
        }
    }

    return nullptr;
}

const TypeDescriptor::Method* TypeDescriptor::findMethod(std::string_view value) const noexcept {
    for (const TypeDescriptor* current = this; current != nullptr; current = current->base) {
        const auto found = std::ranges::find(current->methods, value, &Method::getName);
        if (found != current->methods.end()) {
            return &*found;
        }
    }

    return nullptr;
}

bool TypeDescriptor::isA(const TypeDescriptor& other) const noexcept {
    for (const TypeDescriptor* current = this; current != nullptr; current = current->base) {
        if (current == &other) {
            return true;
        }
    }

    return false;
}

bool TypeDescriptor::checksValidity() const noexcept {
    for (const TypeDescriptor* level = this; level != nullptr; level = level->base) {
        if (level->validity != nullptr) {
            return true;
        }
    }

    return false;
}

bool TypeDescriptor::isValid(const void* object) const {
    const void* current = object;
    for (const TypeDescriptor* level = this; level != nullptr; level = level->base) {
        if (level->validity != nullptr && !level->validity(level->context, current)) {
            return false;
        }

        if (level->base != nullptr) {
            current = level->constUpcast(current);
        }
    }

    return true;
}

Variant TypeDescriptor::read(const void* object, const Property& property) const {
    return property.read(toOwner(object, property.getOwner()));
}

void TypeDescriptor::write(void* object, const Property& property, const Variant& value) const {
    property.write(toOwner(object, property.getOwner()), value);
}

Variant TypeDescriptor::invoke(void* object, const Method& method, std::span<const Variant> arguments) const {
    return method.invoke(toOwner(object, method.getOwner()), arguments);
}

void TypeDescriptor::requireMembers(const void* object, const TypeDescriptor& owner) const {
    if (!isA(owner)) {
        throw std::invalid_argument(std::format("The type \"{}\" does not have the members of \"{}\".", name, owner.getName()));
    }

    if (!isValid(object)) {
        throw std::logic_error(std::format("The object of the type \"{}\" is no longer usable.", name));
    }
}

const void* TypeDescriptor::toOwner(const void* object, const TypeDescriptor& owner) const {
    requireMembers(object, owner);

    const void* current = object;
    for (const TypeDescriptor* level = this; level != &owner; level = level->base) {
        current = level->constUpcast(current);
    }

    return current;
}

void* TypeDescriptor::toOwner(void* object, const TypeDescriptor& owner) const {
    requireMembers(object, owner);

    void* current = object;
    for (const TypeDescriptor* level = this; level != &owner; level = level->base) {
        current = level->upcast(current);
    }

    return current;
}

} // namespace haylen::core
