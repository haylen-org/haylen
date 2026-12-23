#include "net/ScriptedStateSubject.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::net {

haylen::core::Variant ScriptedStateSubject::readValue(lua_State* L, int index, const haylen::net::StateSchema::Field& field) {
    using Kind = haylen::core::Variant::Kind;
    const Kind kind = haylen::core::EnumNames<Kind>::fromName(haylen::core::EnumNames<haylen::net::StateSchema::FieldKind>::name(field.kind)).value_or(Kind::Null);
    return lua::VariantConverter::read(L, index, kind);
}

haylen::core::Variant ScriptedStateSubject::read(std::size_t field) {
    const haylen::net::StateSchema::Field& definition = type.fields[field];
    lua_State* L = tables.push(key);
    lua_pushlstring(L, definition.name.data(), definition.name.size());
    if (lua_rawget(L, -2) == LUA_TNIL) {
        throw std::invalid_argument(std::format("A table that holds an object of the type \"{}\" has no \"{}\", which this player writes. Set the field in the table before it captures the state, or bind the table to the other fields alone.", type.name, definition.name));
    }

    haylen::core::Variant value = readValue(L, -1, definition);
    lua_pop(L, 2);
    return value;
}

void ScriptedStateSubject::write(std::size_t field, const haylen::core::Variant& value) {
    const std::string& name = type.fields[field].name;
    lua_State* L = tables.push(key);
    lua_pushlstring(L, name.data(), name.size());
    lua::VariantConverter::push(L, value);
    lua_rawset(L, -3);
    lua_pop(L, 1);
}

} // namespace haylen::lua::net
