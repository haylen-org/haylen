#include "net/MessagePackExtensions.hpp"

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/core/MessagePackWriter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::net {

// The tables of the functions by type and by metatable go into the user value of the codec once every entry was read, so a codec whose list is refused holds nothing.
void MessagePackExtensions::read(lua_State* L, int codec, int list) {
    const int owner = lua_absindex(L, codec);
    const int entries = lua_absindex(L, list);
    lua_newtable(L);
    lua_newtable(L);
    lua_newtable(L);
    const int tables = lua_gettop(L) - 2;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, entries));
    for (lua_Integer item = 1; item <= count; ++item) {
        if (lua_rawgeti(L, entries, item) != LUA_TTABLE) {
            throw std::invalid_argument(std::format("Item {} of the MessagePack extensions is no table. Give each extension as a table with its \"type\" and its functions.", item));
        }

        readEntry(L, tables, lua_gettop(L));
        lua_pop(L, 1);
    }

    lua::Userdata::setField(L, owner, kDecoders, tables);
    lua::Userdata::setField(L, owner, kEncoders, tables + 1);
    lua::Userdata::setField(L, owner, kTypes, tables + 2);
    lua_pop(L, 3);
}

void MessagePackExtensions::readEntry(lua_State* L, int tables, int entry) {
    const lua::Options fields(L, entry, {kEntryOptions});
    std::optional<std::int64_t> type;
    fields.read("type", type);
    if (!type || *type < -128 || *type > 127) {
        throw std::invalid_argument("The type of a MessagePack extension is an integer from -128 to 127.");
    }

    const auto value = static_cast<std::int8_t>(*type);
    const bool decode = lua_getfield(L, entry, "decode") != LUA_TNIL;
    const bool encode = lua_getfield(L, entry, "encode") != LUA_TNIL;
    const bool metatable = lua_getfield(L, entry, "metatable") != LUA_TNIL;
    const int top = lua_gettop(L);
    if (decode && !lua_isfunction(L, top - 2)) {
        throw std::invalid_argument(std::format("The \"decode\" of the MessagePack extension of type {} is no function.", value));
    }

    if (encode && !lua_isfunction(L, top - 1)) {
        throw std::invalid_argument(std::format("The \"encode\" of the MessagePack extension of type {} is no function.", value));
    }

    if (metatable && !lua_istable(L, top)) {
        throw std::invalid_argument(std::format("The \"metatable\" of the MessagePack extension of type {} is no table.", value));
    }

    if (encode != metatable) {
        throw std::invalid_argument("A MessagePack extension that encodes takes the \"encode\" function with the \"metatable\" of the values it encodes.");
    }

    if (!decode && !encode) {
        throw std::invalid_argument("A MessagePack extension takes a \"decode\" function, an \"encode\" function with its \"metatable\", or both.");
    }

    if (decode) {
        if (decodes(value)) {
            throw std::invalid_argument(std::format("Two MessagePack extensions of one codec decode the type {}. Give each type one decoder.", value));
        }

        lua_pushvalue(L, top - 2);
        lua_rawseti(L, tables, value);
        decoders.set(toIndex(value));
    }

    if (encode) {
        lua_pushvalue(L, top);
        if (lua_rawget(L, tables + 1) != LUA_TNIL) {
            throw std::invalid_argument("Two MessagePack extensions of one codec encode the values of one metatable. Give each metatable one encoder.");
        }

        lua_pop(L, 1);
        lua_pushvalue(L, top);
        lua_pushvalue(L, top - 1);
        lua_rawset(L, tables + 1);
        lua_pushvalue(L, top);
        lua_pushinteger(L, value);
        lua_rawset(L, tables + 2);
        ++encoders;
    }

    lua_pop(L, 3);
}

bool MessagePackExtensions::pushDecoded(lua_State* L, int codec, std::int8_t type, std::span<const std::byte> bytes) const {
    if (!decodes(type)) {
        return false;
    }

    lua::Userdata::pushField(L, codec, kDecoders);
    lua_rawgeti(L, -1, type);
    lua_remove(L, -2);
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    lua_pushinteger(L, type);
    lua_call(L, 2, 1);
    return true;
}

// A value whose metatable no extension encodes leaves the stack as it found it, so the codec writes it as a plain value.
bool MessagePackExtensions::write(lua_State* L, int codec, int index, haylen::core::MessagePackWriter& writer) const {
    if (encoders == 0 || lua_getmetatable(L, index) == 0) {
        return false;
    }

    const int metatable = lua_gettop(L);
    lua::Userdata::pushField(L, codec, kEncoders);
    lua_pushvalue(L, metatable);
    if (lua_rawget(L, -2) == LUA_TNIL) {
        lua_pop(L, 3);
        return false;
    }

    lua::Userdata::pushField(L, codec, kTypes);
    lua_pushvalue(L, metatable);
    lua_rawget(L, -2);
    const auto type = static_cast<std::int8_t>(lua_tointeger(L, -1));
    lua_pop(L, 2);
    lua_pushvalue(L, index);
    lua_call(L, 1, 1);
    if (lua_type(L, -1) != LUA_TSTRING) {
        lua_pop(L, 3);
        throw std::invalid_argument(std::format("The encoder of the MessagePack extension of type {} returned no string of bytes.", type));
    }

    std::size_t length = 0;
    const char* data = lua_tolstring(L, -1, &length);
    writer.writeExtension(type, std::as_bytes(std::span(data, length)));
    lua_pop(L, 3);
    return true;
}

} // namespace haylen::lua::net
