#include "core/kernel/TypesService.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::core {

std::uint32_t TypesService::add(const TypesClient::Definition& definition, TypeAccessorsClient accessorsOfType) {
    const HaylenObject table = accessorsOfType.getObject();
    if (table.table == nullptr) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The type \"{}\" needs the accessors that read its objects.", definition.name));
    }

    const TypeDescriptor::Category category = definition.category == TypesClient::Category::Event ? TypeDescriptor::Category::Event : TypeDescriptor::Category::Object;
    // The contexts of the type learn its id once the registry gave it one, so the accessors receive their objects with it.
    const std::size_t first = accessors.size();
    const Accessor& typeContext = accessors.emplace_back(Accessor{.accessors = table, .registry = &types, .type = 0, .index = 0});
    TypeDescriptor::Definition described{.name = std::string(definition.name), .category = category, .origin = TypeDescriptor::Origin::Native, .type = nullptr, .base = nullptr, .upcast = nullptr, .constUpcast = nullptr, .validity = &TypesService::validityEntry, .context = &typeContext, .properties = {}, .methods = {}};
    described.properties.reserve(definition.properties.size());
    for (std::size_t index = 0; index < definition.properties.size(); ++index) {
        described.properties.push_back(makeProperty(TypesClient::Property::fromC(definition.properties[index]), Accessor{.accessors = table, .registry = &types, .type = 0, .index = static_cast<std::uint32_t>(index)}));
    }

    described.methods.reserve(definition.methods.size());
    for (std::size_t index = 0; index < definition.methods.size(); ++index) {
        const TypesClient::Method method = TypesClient::Method::fromC(definition.methods[index]);
        const Accessor& context = accessors.emplace_back(Accessor{.accessors = table, .registry = &types, .type = 0, .index = static_cast<std::uint32_t>(index)});
        described.methods.emplace_back(std::string(method.name), method.arity, &TypesService::invokeEntry, &context);
    }

    std::uint32_t id = 0;
    try {
        id = types.add(std::move(described)).getId();
    } catch (const std::invalid_argument& failure) {
        accessors.resize(first);
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    for (std::size_t index = first; index < accessors.size(); ++index) {
        accessors[index].type = id;
    }

    return id;
}

std::uint32_t TypesService::find(std::string_view name) {
    const TypeDescriptor* found = types.find(name);
    if (found == nullptr) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No type is named \"{}\". Add it with \"add\" first, or require a service of the plugin that adds it, so that plugin starts before.", name));
    }

    return found->getId();
}

TypesClient::Description TypesService::describe(std::uint32_t type) {
    const TypeDescriptor& described = requireType(type);
    const std::span<const TypeDescriptor::Property> declared = described.getProperties();
    describedProperties.clear();
    describedProperties.reserve(declared.size());
    describedLists.assign(declared.size(), {});
    for (std::size_t index = 0; index < declared.size(); ++index) {
        describedProperties.push_back(describeProperty(declared[index], describedLists[index]));
    }

    describedMethods.clear();
    describedMethods.reserve(described.getMethods().size());
    for (const TypeDescriptor::Method& method : described.getMethods()) {
        describedMethods.push_back(TypesClient::Method::toC({.name = method.getName(), .arity = static_cast<std::uint32_t>(method.getArity())}));
    }

    const TypesClient::Category category = described.getCategory() == TypeDescriptor::Category::Event ? TypesClient::Category::Event : TypesClient::Category::Object;
    const std::string_view base = described.getBase() == nullptr ? std::string_view() : std::string_view(described.getBase()->getName());
    return {.name = described.getName(), .category = category, .base = base, .eventName = described.getEventName(), .properties = describedProperties, .methods = describedMethods};
}

std::uint32_t TypesService::findProperty(std::uint32_t type, std::string_view name) {
    const TypeDescriptor& owner = requireType(type);
    const TypeDescriptor::Property* found = owner.findProperty(name);
    if (found == nullptr) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The type \"{}\" has no property \"{}\".", owner.getName(), name));
    }

    const auto [entry, added] = propertyIds.try_emplace(found, static_cast<std::uint32_t>(properties.size()));
    if (added) {
        properties.push_back(found);
    }

    return entry->second;
}

std::uint32_t TypesService::findMethod(std::uint32_t type, std::string_view name) {
    const TypeDescriptor& owner = requireType(type);
    const TypeDescriptor::Method* found = owner.findMethod(name);
    if (found == nullptr) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The type \"{}\" has no method \"{}\".", owner.getName(), name));
    }

    const auto [entry, added] = methodIds.try_emplace(found, static_cast<std::uint32_t>(methods.size()));
    if (added) {
        methods.push_back(found);
    }

    return entry->second;
}

const Variant& TypesService::read(HaylenInstance target, std::uint32_t property) {
    if (property >= properties.size()) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, "The property was never found. Find it with \"Types.findProperty\" first.");
    }

    const TypeDescriptor::Property& found = *properties[property];
    const TypeDescriptor& type = requireInstance(target, found.getOwner());
    result = admit(types, type.read(target.pointer, found));
    return result;
}

// The value of an event belongs to whoever published it, so a listener reads it and never changes it.
void TypesService::write(HaylenInstance target, std::uint32_t property, const Variant& value) {
    if (property >= properties.size()) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, "The property was never found. Find it with \"Types.findProperty\" first.");
    }

    const TypeDescriptor::Property& found = *properties[property];
    const TypeDescriptor& type = requireInstance(target, found.getOwner());
    if (type.getCategory() == TypeDescriptor::Category::Event) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The event \"{}\" is read-only.", type.getName()));
    }

    if (found.isReadOnly()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The property \"{}\" of \"{}\" is read-only.", found.getName(), found.getOwner().getName()));
    }

    const Variant admitted = admit(types, value);
    try {
        type.write(target.pointer, found, admitted);
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

const Variant& TypesService::invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) {
    if (method >= methods.size()) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, "The method was never found. Find it with \"Types.findMethod\" first.");
    }

    const TypeDescriptor::Method& found = *methods[method];
    const TypeDescriptor& type = requireInstance(target, found.getOwner());
    if (arguments.size() != found.getArity()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The method \"{}\" of \"{}\" takes {} arguments, not {}.", found.getName(), found.getOwner().getName(), found.getArity(), arguments.size()));
    }

    // The method may invoke another one through the service while its arguments are in use, so the storage of the arguments leaves the service for the call.
    std::vector<Variant> values = std::exchange(given, {});
    values.clear();
    for (const HaylenVariant& argument : arguments) {
        values.push_back(admit(types, ContractValues::fromCallVariant(argument)));
    }

    result = admit(types, type.invoke(target.pointer, found, values));
    given = std::move(values);
    return result;
}

Variant TypesService::readEntry(const void* context, const void* object) {
    return admit(getRegistry(context), toClient(context).read(toInstance(context, object), static_cast<const Accessor*>(context)->index));
}

void TypesService::writeEntry(const void* context, void* object, const Variant& value) {
    toClient(context).write(toInstance(context, object), static_cast<const Accessor*>(context)->index, admit(getRegistry(context), value));
}

Variant TypesService::invokeEntry(const void* context, void* object, std::span<const Variant> arguments) {
    std::vector<HaylenVariant> values;
    values.reserve(arguments.size());
    for (const Variant& argument : arguments) {
        values.push_back(ContractValues::toCallVariant(admit(getRegistry(context), argument)));
    }

    return admit(getRegistry(context), toClient(context).invoke(toInstance(context, object), static_cast<const Accessor*>(context)->index, values));
}

bool TypesService::validityEntry(const void* context, const void* object) {
    return toClient(context).isValid(toInstance(context, object));
}

// The contract names the type of an object by its id and C++ by its C++ type, so every value that crosses here gets both, and nobody receives an object that its type calls gone.
Variant TypesService::admit(const TypeRegistry& registry, Variant value) {
    if (value.getKind() != Variant::Kind::Object || value.getObject().pointer == nullptr) {
        return value;
    }

    Variant::Object object;
    try {
        object = registry.resolve(value.getObject());
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    requireUsable(registry.at(*object.typeId), object.pointer);
    return Variant::fromObject(object);
}

const TypeRegistry& TypesService::getRegistry(const void* context) noexcept {
    return *static_cast<const Accessor*>(context)->registry;
}

TypeAccessorsClient TypesService::toClient(const void* context) noexcept {
    return TypeAccessorsClient(static_cast<const Accessor*>(context)->accessors);
}

// The accessors of a type receive each object with the id of the type, so one object of accessors serves every object of the type.
HaylenInstance TypesService::toInstance(const void* context, const void* object) noexcept {
    return {.type = static_cast<const Accessor*>(context)->type, .pointer = const_cast<void*>(object)};
}

TypeDescriptor::Property TypesService::makeProperty(const TypesClient::Property& property, Accessor place) {
    const auto kind = static_cast<std::size_t>(property.kind);
    if (kind >= kKinds.size()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The property \"{}\" has no kind that the engine knows.", property.name));
    }

    // A default of null names no default, since a property of the contract never holds null.
    std::optional<Variant> defaultValue;
    if (property.defaultValue.getKind() != Variant::Kind::Null) {
        defaultValue = property.defaultValue;
    }

    TypeDescriptor::PropertyOptions options{.flags = {}, .range = std::nullopt, .unit = std::string(property.unit), .defaultValue = std::move(defaultValue), .group = std::string(property.group), .hint = std::string(property.hint)};
    for (const std::uint32_t mark : property.marks) {
        options.flags.serialize = options.flags.serialize || mark == static_cast<std::uint32_t>(TypesClient::Mark::Serialize);
        options.flags.animate = options.flags.animate || mark == static_cast<std::uint32_t>(TypesClient::Mark::Animate);
        options.flags.inspect = options.flags.inspect || mark == static_cast<std::uint32_t>(TypesClient::Mark::Inspect);
        options.flags.asset = options.flags.asset || mark == static_cast<std::uint32_t>(TypesClient::Mark::Asset);
    }

    if (property.range.minimum != 0.0 || property.range.maximum != 0.0) {
        options.range = TypeDescriptor::Range{.min = property.range.minimum, .max = property.range.maximum, .step = property.range.step};
    }

    const Accessor& context = accessors.emplace_back(place);
    const bool readOnly = property.access == TypesClient::Access::ReadOnly;
    const TypeDescriptor::Property::Access access{.kind = kKinds[kind], .nullable = false, .objectType = nullptr, .reader = &TypesService::readEntry, .writer = readOnly ? nullptr : &TypesService::writeEntry, .enumName = nullptr, .enumValue = nullptr, .context = &context};
    try {
        return {std::string(property.name), access, std::move(options)};
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

HaylenCoreTypesPropertyDescription TypesService::describeProperty(const TypeDescriptor::Property& property, PropertyLists& lists) const {
    lists.marks = toMarks(property.getFlags());
    for (const std::string_view name : property.getEnumNames()) {
        lists.enumValues.push_back(TypesClient::EnumValue::toC({.name = name, .value = property.findEnumValue(name).value()}));
    }

    for (const std::string& choice : property.getChoices()) {
        lists.choices.push_back(ContractValues::toC(std::string_view(choice)));
    }

    TypesClient::Property declared{.name = property.getName(), .kind = toContract(property.getKind()), .access = property.isReadOnly() ? TypesClient::Access::ReadOnly : TypesClient::Access::ReadWrite, .marks = lists.marks, .unit = property.getUnit(), .range = {}, .defaultValue = {}, .group = property.getGroup(), .hint = property.getHint()};
    if (property.getRange().has_value()) {
        declared.range = {.minimum = property.getRange()->min, .maximum = property.getRange()->max, .step = property.getRange()->step};
    }

    const TypeDescriptor* object = property.getObjectType() == nullptr ? nullptr : types.find(*property.getObjectType());
    TypesClient::PropertyDescription described{.property = declared, .nullable = property.isNullable(), .hasItemKind = property.getItemKind().has_value(), .itemKind = {}, .objectType = object == nullptr ? std::string_view() : std::string_view(object->getName()), .enumValues = lists.enumValues, .choices = lists.choices};
    if (property.getItemKind().has_value()) {
        described.itemKind = toContract(*property.getItemKind());
    }

    // The default points into the descriptor, which lives as long as the registry. An object lasts only for a call, so a default that holds one crosses as none.
    HaylenCoreTypesPropertyDescription crossing = TypesClient::PropertyDescription::toC(described);
    const std::optional<Variant>& defaultValue = property.getDefaultValue();
    if (defaultValue.has_value() && defaultValue->canCross()) {
        crossing.property.defaultValue = ContractValues::toC(*defaultValue);
    }

    return crossing;
}

TypesClient::Kind TypesService::toContract(Variant::Kind kind) {
    const auto place = std::ranges::find(kKinds, kind);
    return static_cast<TypesClient::Kind>(std::distance(kKinds.begin(), place));
}

std::vector<std::uint32_t> TypesService::toMarks(const TypeDescriptor::Flags& flags) {
    const std::array<std::pair<bool, TypesClient::Mark>, 4> every{{{flags.serialize, TypesClient::Mark::Serialize}, {flags.animate, TypesClient::Mark::Animate}, {flags.inspect, TypesClient::Mark::Inspect}, {flags.asset, TypesClient::Mark::Asset}}};
    std::vector<std::uint32_t> marks;
    for (const auto& [marked, mark] : every) {
        if (marked) {
            marks.push_back(static_cast<std::uint32_t>(mark));
        }
    }

    return marks;
}

const TypeDescriptor& TypesService::requireType(std::uint32_t type) const {
    if (type >= types.size()) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No type has the id {}. Use an id that \"add\" or \"find\" returned in this engine.", type));
    }

    return types.at(type);
}

const TypeDescriptor& TypesService::requireInstance(HaylenInstance target, const TypeDescriptor& owner) const {
    if (target.pointer == nullptr || target.type >= types.size()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The object is no object of a registered type.");
    }

    const TypeDescriptor& type = types.at(target.type);
    if (!type.isA(owner)) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The type \"{}\" does not have the members of \"{}\".", type.getName(), owner.getName()));
    }

    requireUsable(type, target.pointer);
    return type;
}

void TypesService::requireUsable(const TypeDescriptor& type, const void* object) {
    if (!type.isValid(object)) {
        throw ContractError(HAYLEN_RESULT_STALE, std::format("The object of the type \"{}\" is no longer usable.", type.getName()));
    }
}

} // namespace haylen::core
