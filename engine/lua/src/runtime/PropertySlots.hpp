#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"

struct lua_State;

namespace haylen::lua {

// The properties of a type that a script describes by their default values, whose values lie in an array of variants with one slot for each property, such as the values of a component type or a component kind of Lua.
class PropertySlots final {
  public:
    // A type of Lua holds at most this many properties.
    static constexpr std::size_t kMaxProperties = 64;

    struct Property {
        std::string name;
        haylen::core::Variant defaultValue;

        // What tools show of the property and the choices of a text, without its marks and its default value.
        haylen::core::TypeDescriptor::PropertyOptions options{};
    };

    // What the properties belong to in the messages, such as the `component type` named `spinner`.
    struct Owner {
        std::string_view noun;
        std::string_view name;
    };

    // Reads a table that maps the names of the properties to their default values, or to tables with the `default` and the description of a property, `{default, range = {min, max, step}, options, unit, group, hint, asset}`, in the order of their names, so the type is the same however Lua orders the table.
    [[nodiscard]] static std::vector<Property> read(lua_State* L, int index, const Owner& owner);

    // Returns the type named `name` with a slot for each property, which a type of the same name and properties that a script added before, such as by a module that reloads, already registered. Throws `std::invalid_argument` for a name of a type of the engine and for a type of the name whose properties differ in more than their default values.
    [[nodiscard]] static const haylen::core::TypeDescriptor& describe(haylen::core::TypeRegistry& registry, std::string name, std::span<const Property> properties, const Owner& owner);

    // Whether a script registered the type before with properties that differ in more than their default values, which only a restart of the app changes.
    [[nodiscard]] static bool changes(const haylen::core::TypeRegistry& registry, std::string_view name, std::span<const Property> properties);

  private:
    static constexpr std::array<std::string_view, 7> kPropertyFields{"default", "range", "options", "unit", "group", "hint", "asset"};
    static constexpr std::array<std::string_view, 3> kRangeFields{"min", "max", "step"};

    // Reads the property at the top of the stack, a default value or a table that describes the property.
    [[nodiscard]] static Property readProperty(lua_State* L, std::string_view name, const Owner& owner);
    [[nodiscard]] static haylen::core::Variant readDefault(lua_State* L, std::string_view name, const Owner& owner);
    [[nodiscard]] static haylen::core::TypeDescriptor::Range readRange(lua_State* L, int index);

    // Whether a property of a registered type is the one that the script describes, besides its default value, which the registry does not keep.
    [[nodiscard]] static bool isSame(const haylen::core::TypeDescriptor::Property& held, const Property& property);
    [[nodiscard]] static bool areSame(const haylen::core::TypeDescriptor& known, std::span<const Property> properties);

    [[nodiscard]] static std::array<std::size_t, kMaxProperties> makeSlots() noexcept;
    [[nodiscard]] static haylen::core::Variant readSlot(const void* context, const void* object);
    static void writeSlot(const void* context, void* object, const haylen::core::Variant& value);
    [[nodiscard]] static bool isAnimated(haylen::core::Variant::Kind kind) noexcept;

    // The place of each property in the values, which the accessors of every type of Lua share as their contexts, so a type outlives what registered it.
    static const std::array<std::size_t, kMaxProperties> kSlots;
};

} // namespace haylen::lua
