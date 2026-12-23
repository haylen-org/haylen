#include "core/TypesBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::core {

void TypesBinding::pushProperty(lua_State* L, const haylen::core::TypeDescriptor::Property& property) {
    lua_createtable(L, 0, 16);
    lua::Stack::push(L, property.getName());
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, property.isEnum() ? std::string_view("enum") : haylen::core::EnumNames<haylen::core::Variant::Kind>::name(property.getKind()));
    lua_setfield(L, -2, "kind");
    lua::Stack::push(L, property.isReadOnly());
    lua_setfield(L, -2, "readOnly");
    lua::Stack::push(L, property.isNullable());
    lua_setfield(L, -2, "nullable");

    const haylen::core::TypeDescriptor::Flags& flags = property.getFlags();
    lua::Stack::push(L, flags.serialize);
    lua_setfield(L, -2, "serialize");
    lua::Stack::push(L, flags.animate);
    lua_setfield(L, -2, "animate");
    lua::Stack::push(L, flags.inspect);
    lua_setfield(L, -2, "inspect");
    lua::Stack::push(L, flags.asset);
    lua_setfield(L, -2, "asset");

    if (const std::optional<haylen::core::TypeDescriptor::Range>& range = property.getRange()) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, range->min);
        lua_setfield(L, -2, "min");
        lua::Stack::push(L, range->max);
        lua_setfield(L, -2, "max");
        lua::Stack::push(L, range->step);
        lua_setfield(L, -2, "step");
        lua_setfield(L, -2, "range");
    }

    if (!property.getUnit().empty()) {
        lua::Stack::push(L, property.getUnit());
        lua_setfield(L, -2, "unit");
    }

    if (const std::optional<haylen::core::Variant>& value = property.getDefaultValue()) {
        lua::VariantConverter::pushProperty(L, property, *value);
        lua_setfield(L, -2, "defaultValue");
    }

    if (!property.getGroup().empty()) {
        lua::Stack::push(L, property.getGroup());
        lua_setfield(L, -2, "group");
    }

    if (!property.getHint().empty()) {
        lua::Stack::push(L, property.getHint());
        lua_setfield(L, -2, "hint");
    }

    if (property.isEnum()) {
        const std::vector<std::string_view> names = property.getEnumNames();
        lua_createtable(L, static_cast<int>(names.size()), 0);
        for (std::size_t index = 0; index < names.size(); ++index) {
            lua::Stack::push(L, names[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "options");
    }
}

void TypesBinding::pushMethod(lua_State* L, const haylen::core::TypeDescriptor::Method& method) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, method.getName());
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, method.getArity());
    lua_setfield(L, -2, "arity");
}

// Returns the names of every registered type, in the order they registered.
int TypesBinding::list(lua_State* L) {
    const haylen::core::TypeRegistry& types = lua::Runtime::getEngine(L).getTypes();
    const auto count = static_cast<haylen::core::TypeDescriptor::Id>(types.size());
    lua_createtable(L, static_cast<int>(count), 0);
    for (haylen::core::TypeDescriptor::Id id = 0; id < count; ++id) {
        lua::Stack::push(L, types.at(id).getName());
        lua_rawseti(L, -2, static_cast<lua_Integer>(id) + 1);
    }

    return 1;
}

// Returns `{name, category, base, eventName, properties, methods}` for the type named `name`, with the properties and methods it declares itself, or nil when no type has the name.
int TypesBinding::describe(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const haylen::core::TypeDescriptor* type = lua::Runtime::getEngine(L).getTypes().find(name);
    if (type == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 6);
    lua::Stack::push(L, type->getName());
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::core::TypeDescriptor::Category>::name(type->getCategory()));
    lua_setfield(L, -2, "category");
    if (type->getBase() != nullptr) {
        lua::Stack::push(L, type->getBase()->getName());
        lua_setfield(L, -2, "base");
    }

    if (!type->getEventName().empty()) {
        lua::Stack::push(L, type->getEventName());
        lua_setfield(L, -2, "eventName");
    }

    lua_createtable(L, static_cast<int>(type->getProperties().size()), 0);
    lua_Integer index = 0;
    for (const haylen::core::TypeDescriptor::Property& property : type->getProperties()) {
        pushProperty(L, property);
        lua_rawseti(L, -2, ++index);
    }

    lua_setfield(L, -2, "properties");

    lua_createtable(L, static_cast<int>(type->getMethods().size()), 0);
    index = 0;
    for (const haylen::core::TypeDescriptor::Method& method : type->getMethods()) {
        pushMethod(L, method);
        lua_rawseti(L, -2, ++index);
    }

    lua_setfield(L, -2, "methods");
    return 1;
}

int TypesBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"list", &lua::Binding::native<&list>},
        {"describe", &lua::Binding::native<&describe>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void TypesBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.types", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
