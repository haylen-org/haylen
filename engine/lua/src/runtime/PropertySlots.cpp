#include "runtime/PropertySlots.hpp"

#include <lua.hpp>

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua {

using haylen::core::TypeDescriptor;
using haylen::core::Variant;

const std::array<std::size_t, PropertySlots::kMaxProperties> PropertySlots::kSlots = makeSlots();

std::array<std::size_t, PropertySlots::kMaxProperties> PropertySlots::makeSlots() noexcept {
    std::array<std::size_t, kMaxProperties> slots{};
    for (std::size_t slot = 0; slot < kMaxProperties; ++slot) {
        slots[slot] = slot;
    }

    return slots;
}

Variant PropertySlots::readSlot(const void* context, const void* object) {
    return static_cast<const Variant*>(object)[*static_cast<const std::size_t*>(context)];
}

void PropertySlots::writeSlot(const void* context, void* object, const Variant& value) {
    static_cast<Variant*>(object)[*static_cast<const std::size_t*>(context)] = value;
}

bool PropertySlots::isAnimated(Variant::Kind kind) noexcept {
    return kind == Variant::Kind::Number || kind == Variant::Kind::Vec2 || kind == Variant::Kind::Vec3 || kind == Variant::Kind::Vec4 || kind == Variant::Kind::Quat || kind == Variant::Kind::Color;
}

std::vector<PropertySlots::Property> PropertySlots::read(lua_State* L, int index, const Owner& owner) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    std::vector<Property> properties;
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::invalid_argument(std::format("The \"properties\" of the {} \"{}\" map the names of the properties to their default values.", owner.noun, owner.name));
        }

        properties.push_back(readProperty(L, lua_tostring(L, -2), owner));
        lua_pop(L, 1);
    }

    if (properties.size() > kMaxProperties) {
        throw std::invalid_argument(std::format("The {} \"{}\" holds more properties than the {} that a {} of Lua takes.", owner.noun, owner.name, kMaxProperties, owner.noun));
    }

    std::ranges::sort(properties, {}, &Property::name);
    return properties;
}

PropertySlots::Property PropertySlots::readProperty(lua_State* L, std::string_view name, const Owner& owner) {
    const int value = lua_gettop(L);
    if (!lua_istable(L, value)) {
        return {.name = std::string(name), .defaultValue = readDefault(L, name, owner)};
    }

    const lua::Options fields(L, value, {kPropertyFields});
    lua_getfield(L, value, "default");
    Property property{.name = std::string(name), .defaultValue = readDefault(L, name, owner)};
    const Variant::Kind kind = property.defaultValue.getKind();
    fields.read("unit", property.options.unit);
    fields.read("group", property.options.group);
    fields.read("hint", property.options.hint);
    fields.read("asset", property.options.flags.asset);
    fields.read("options", property.options.choices);
    if (kind != Variant::Kind::String && (property.options.flags.asset || !property.options.choices.empty())) {
        throw std::invalid_argument(std::format("The property \"{}\" of the {} \"{}\" holds no text, and only a text takes \"options\" and \"asset\".", name, owner.noun, owner.name));
    }

    if (!property.options.choices.empty() && std::ranges::find(property.options.choices, property.defaultValue.getString()) == property.options.choices.end()) {
        throw std::invalid_argument(std::format("The default value \"{}\" of the property \"{}\" of the {} \"{}\" is none of its \"options\".", property.defaultValue.getString(), name, owner.noun, owner.name));
    }

    if (lua_getfield(L, value, "range") != LUA_TNIL) {
        property.options.range = readRange(L, lua_gettop(L));
        const TypeDescriptor::Range& range = *property.options.range;
        if (kind != Variant::Kind::Number || property.defaultValue.getNumber() < range.min || property.defaultValue.getNumber() > range.max) {
            throw std::invalid_argument(std::format("The \"range\" of the property \"{}\" of the {} \"{}\" goes from \"min\" to \"max\" around a default value that is a number.", name, owner.noun, owner.name));
        }
    }

    lua_settop(L, value);
    return property;
}

// A whole number is a number of Lua, so its property takes any number.
Variant PropertySlots::readDefault(lua_State* L, std::string_view name, const Owner& owner) {
    Variant value = lua::VariantConverter::read(L, -1);
    if (value.getKind() == Variant::Kind::Integer) {
        value = Variant::fromNumber(static_cast<double>(value.getInteger()));
    }

    const Variant::Kind kind = value.getKind();
    if (kind == Variant::Kind::Null || kind == Variant::Kind::Object || kind == Variant::Kind::List || kind == Variant::Kind::Map) {
        throw std::invalid_argument(std::format("The property \"{}\" of the {} \"{}\" takes a boolean, a number, a string, a vector, a quaternion or a color as its default value.", name, owner.noun, owner.name));
    }

    return value;
}

TypeDescriptor::Range PropertySlots::readRange(lua_State* L, int index) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kRangeFields});
    TypeDescriptor::Range range;
    fields.read("min", range.min);
    fields.read("max", range.max);
    fields.read("step", range.step);
    return range;
}

bool PropertySlots::isSame(const TypeDescriptor::Property& held, const Property& property) {
    if (held.getName() != property.name || held.getKind() != property.defaultValue.getKind()) {
        return false;
    }

    const TypeDescriptor::PropertyOptions& options = property.options;
    const bool sameValues = held.getChoices() == options.choices && held.getRange() == options.range && held.getFlags().asset == options.flags.asset;
    return sameValues && held.getUnit() == options.unit && held.getGroup() == options.group && held.getHint() == options.hint;
}

bool PropertySlots::areSame(const TypeDescriptor& known, std::span<const Property> properties) {
    return std::ranges::equal(known.getProperties(), properties, &isSame);
}

bool PropertySlots::changes(const haylen::core::TypeRegistry& registry, std::string_view name, std::span<const Property> properties) {
    const TypeDescriptor* known = registry.find(name);
    return known != nullptr && known->getOrigin() == TypeDescriptor::Origin::Script && !areSame(*known, properties);
}

const TypeDescriptor& PropertySlots::describe(haylen::core::TypeRegistry& registry, std::string name, std::span<const Property> properties, const Owner& owner) {
    if (const TypeDescriptor* known = registry.find(name)) {
        if (known->getOrigin() != TypeDescriptor::Origin::Script || !areSame(*known, properties)) {
            throw std::invalid_argument(std::format("The {} \"{}\" holds other properties than the type of the name that the app added before, or its name belongs to a type of the engine. Restart the app to change the properties of a {}.", owner.noun, owner.name, owner.noun));
        }

        return *known;
    }

    TypeDescriptor::Definition values{.name = std::move(name), .origin = TypeDescriptor::Origin::Script};
    for (std::size_t slot = 0; slot < properties.size(); ++slot) {
        const Variant::Kind kind = properties[slot].defaultValue.getKind();
        const TypeDescriptor::Property::Access access{.kind = kind, .reader = &readSlot, .writer = &writeSlot, .context = &kSlots[slot]};
        TypeDescriptor::PropertyOptions options = properties[slot].options;
        options.flags.serialize = true;
        options.flags.animate = isAnimated(kind);
        options.flags.inspect = true;
        values.properties.emplace_back(properties[slot].name, access, std::move(options));
    }

    return registry.add(std::move(values));
}

} // namespace haylen::lua
