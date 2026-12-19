#include "haylen/core/TypeDescriptor.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <stdexcept>

#include "haylen/core/VariantMath.hpp"

namespace haylen::core {

TypeDescriptor::Property::Property(std::string propertyName, Access propertyAccess, PropertyOptions propertyOptions) : name(std::move(propertyName)), access(propertyAccess), options(std::move(propertyOptions)) {
    if (access.reader == nullptr) {
        throw std::invalid_argument(std::format("The property \"{}\" needs a reader.", name));
    }

    if (access.kind == Variant::Kind::Object && access.objectType == nullptr) {
        throw std::invalid_argument(std::format("The object property \"{}\" needs the type of its objects.", name));
    }

    // A tween writes the values between the ends of a property, which only a writable value that is never empty and whose kind has values between them holds.
    const bool travels = access.writer != nullptr && !access.nullable && access.enumName == nullptr && VariantMath::isAnimatable(access.kind);
    if (options.flags.animate && !travels) {
        throw std::invalid_argument(std::format("The property \"{}\" cannot be marked to animate. Only a property with a setter that always holds a number, an integer that is not an enum, a vector, a rotation, a color or a text animates.", name));
    }
}

std::string_view TypeDescriptor::Property::getEnumName(std::int64_t value) const {
    return access.enumName != nullptr ? access.enumName(value) : std::string_view{};
}

std::optional<std::int64_t> TypeDescriptor::Property::findEnumValue(std::string_view value) const {
    return access.enumValue != nullptr ? access.enumValue(value) : std::nullopt;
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
    if (access.any || (access.nullable && given == Variant::Kind::Null)) {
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
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" takes a value of the kind \"{}\", not \"{}\".", name, owner->getName(), Variant::kindName(access.kind), Variant::kindName(given)));
    }

    if (given == Variant::Kind::Object && (value.getObject().type == nullptr || *value.getObject().type != *access.objectType)) {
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

std::string_view TypeDescriptor::categoryName(Category value) noexcept {
    const auto found = std::ranges::find(kCategoryNames, value, &std::pair<std::string_view, Category>::second);
    return found != kCategoryNames.end() ? found->first : std::string_view{};
}

std::optional<TypeDescriptor::Category> TypeDescriptor::categoryFromName(std::string_view value) noexcept {
    const auto found = std::ranges::find(kCategoryNames, value, &std::pair<std::string_view, Category>::first);
    return found != kCategoryNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view TypeDescriptor::originName(Origin value) noexcept {
    const auto found = std::ranges::find(kOriginNames, value, &std::pair<std::string_view, Origin>::second);
    return found != kOriginNames.end() ? found->first : std::string_view{};
}

std::optional<TypeDescriptor::Origin> TypeDescriptor::originFromName(std::string_view value) noexcept {
    const auto found = std::ranges::find(kOriginNames, value, &std::pair<std::string_view, Origin>::first);
    return found != kOriginNames.end() ? std::optional(found->second) : std::nullopt;
}

} // namespace haylen::core
