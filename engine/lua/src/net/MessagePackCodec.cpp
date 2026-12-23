#include "net/MessagePackCodec.hpp"

#include <lua.hpp>

#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>

#include "haylen/core/MessagePackWriter.hpp"
#include "haylen/lua/Bytes.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "net/MessagePackExtensions.hpp"

namespace haylen::lua::net {

void MessagePackCodec::push(lua_State* L, std::span<const std::byte> bytes, const Codec& codec, const DecodeOptions& options) {
    haylen::core::MessagePackReader reader(bytes);
    pushValue(L, {.reader = reader, .codec = codec, .options = options});
}

void MessagePackCodec::pushValue(lua_State* L, const Decoding& decoding) {
    luaL_checkstack(L, 4, "The MessagePack value nests too deeply.");
    const haylen::core::MessagePackReader::Value value = decoding.reader.read();
    switch (value.kind) {
    case haylen::core::MessagePackReader::Kind::Nil:
        lua_pushnil(L);
        return;
    case haylen::core::MessagePackReader::Kind::Boolean:
        lua_pushboolean(L, value.boolean ? 1 : 0);
        return;
    case haylen::core::MessagePackReader::Kind::Integer:
        lua_pushinteger(L, static_cast<lua_Integer>(value.integer));
        return;
    case haylen::core::MessagePackReader::Kind::UnsignedInteger:
        if (decoding.options.largeIntegers == LargeIntegers::Refuse) {
            throw std::invalid_argument(std::format("The bytes hold the integer {}, above {}, the largest Lua integer. Decode with the option \"largeIntegers\" set to \"signed\" to read the negative integer of the same 64 bits.", value.unsignedInteger, std::numeric_limits<lua_Integer>::max()));
        }

        lua_pushinteger(L, static_cast<lua_Integer>(value.unsignedInteger));
        return;
    case haylen::core::MessagePackReader::Kind::Float:
        lua_pushnumber(L, value.number);
        return;
    case haylen::core::MessagePackReader::Kind::Text:
    case haylen::core::MessagePackReader::Kind::Binary:
        lua_pushlstring(L, reinterpret_cast<const char*>(value.bytes.data()), value.bytes.size());
        return;
    case haylen::core::MessagePackReader::Kind::Array:
        pushArray(L, decoding, value.count);
        return;
    case haylen::core::MessagePackReader::Kind::Map:
        pushMap(L, decoding, value.count);
        return;
    case haylen::core::MessagePackReader::Kind::Extension:
    case haylen::core::MessagePackReader::Kind::Timestamp:
        pushExtension(L, decoding, value);
        return;
    }
}

// A timestamp becomes a `haylen.MessagePackTimestamp` unless an extension of the codec decodes the type -1 itself.
void MessagePackCodec::pushExtension(lua_State* L, const Decoding& decoding, const haylen::core::MessagePackReader::Value& value) {
    const MessagePackExtensions* extensions = decoding.codec.extensions;
    if (extensions != nullptr && extensions->pushDecoded(L, decoding.codec.index, value.extension, value.bytes)) {
        return;
    }

    if (value.kind == haylen::core::MessagePackReader::Kind::Timestamp) {
        lua::Userdata::emplace<haylen::core::MessagePackTimestamp>(L, value.timestamp);
        return;
    }

    throw std::invalid_argument(std::format("The bytes hold an extension of type {}, which no extension of the codec decodes. Decode them with a codec of \"net.newMessagePack\" whose \"extensions\" decode the type.", value.extension));
}

// An array carries the array marker of Varn, as the arrays of `json.decode` do, so it encodes back to an array even when it is empty.
void MessagePackCodec::pushArray(lua_State* L, const Decoding& decoding, std::uint32_t count) {
    lua_createtable(L, static_cast<int>(count), 0);
    lua::JsonConverter::markArray(L, -1);
    for (std::uint32_t item = 1; item <= count; ++item) {
        pushValue(L, decoding);
        lua_rawseti(L, -2, static_cast<lua_Integer>(item));
    }
}

void MessagePackCodec::pushMap(lua_State* L, const Decoding& decoding, std::uint32_t count) {
    lua_createtable(L, 0, static_cast<int>(count));
    for (std::uint32_t entry = 0; entry < count; ++entry) {
        pushValue(L, decoding);
        if (lua_isnil(L, -1)) {
            throw std::invalid_argument("The bytes hold a map with a nil key, which a Lua table cannot hold.");
        }

        if (lua_type(L, -1) == LUA_TNUMBER && std::isnan(lua_tonumber(L, -1))) {
            throw std::invalid_argument("The bytes hold a map with a key that is not a number, which a Lua table cannot hold.");
        }

        pushValue(L, decoding);
        lua_rawset(L, -3);
    }
}

void MessagePackCodec::refuse(const char* reason) {
    throw std::invalid_argument(std::string("The value cannot be encoded as MessagePack: ") + reason + ".");
}

void MessagePackCodec::write(lua_State* L, int index, const Codec& codec, haylen::core::MessagePackWriter& writer) {
    writeValue(L, lua_absindex(L, index), {.codec = codec, .writer = writer}, 0);
}

bool MessagePackCodec::writeExtension(lua_State* L, int index, const Encoding& encoding) {
    const MessagePackExtensions* extensions = encoding.codec.extensions;
    return extensions != nullptr && extensions->write(L, encoding.codec.index, index, encoding.writer);
}

void MessagePackCodec::writeValue(lua_State* L, int index, const Encoding& encoding, int depth) {
    switch (lua_type(L, index)) {
    case LUA_TNIL:
        encoding.writer.writeNil();
        return;
    case LUA_TBOOLEAN:
        encoding.writer.writeBoolean(lua_toboolean(L, index) != 0);
        return;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index) != 0) {
            encoding.writer.writeInteger(static_cast<std::int64_t>(lua_tointeger(L, index)));
        } else {
            encoding.writer.writeDouble(lua_tonumber(L, index));
        }

        return;
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        encoding.writer.writeText({text, length});
        return;
    }
    case LUA_TTABLE:
        if (!writeExtension(L, index, encoding)) {
            writeTable(L, index, encoding, depth + 1);
        }

        return;
    case LUA_TUSERDATA:
        if (const lua::Bytes* bytes = lua::Userdata::test<lua::Bytes>(L, index)) {
            encoding.writer.writeBinary(bytes->data);
            return;
        }

        if (const auto* timestamp = lua::Userdata::test<haylen::core::MessagePackTimestamp>(L, index)) {
            encoding.writer.writeTimestamp(*timestamp);
            return;
        }

        if (!writeExtension(L, index, encoding)) {
            refuse("it holds a userdata that no extension of the codec encodes");
        }

        return;
    default:
        throw std::invalid_argument(std::format("The value cannot be encoded as MessagePack: it holds a {}, which MessagePack cannot hold.", luaL_typename(L, index)));
    }
}

// A map gives its count before its entries, so the entries are counted first, and a table that an extension of the app changes between the count and the entries fails instead of writing a broken message.
void MessagePackCodec::writeTable(lua_State* L, int table, const Encoding& encoding, int depth) {
    if (depth > kMaxDepth) {
        refuse("it nests deeper than 128 levels");
    }

    luaL_checkstack(L, 4, "The value nests too deeply to encode as MessagePack.");
    const lua::JsonConverter::Marker kind = lua::JsonConverter::marker(L, table);
    if (kind == lua::JsonConverter::Marker::Array || (kind == lua::JsonConverter::Marker::None && lua::JsonConverter::isSequence(L, table))) {
        const auto length = static_cast<lua_Integer>(lua_rawlen(L, table));
        encoding.writer.writeArray(static_cast<std::uint32_t>(length));
        for (lua_Integer item = 1; item <= length; ++item) {
            lua_rawgeti(L, table, item);
            writeValue(L, lua_gettop(L), encoding, depth);
            lua_pop(L, 1);
        }

        return;
    }

    std::uint32_t count = 0;
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        lua_pop(L, 1);
        ++count;
    }

    encoding.writer.writeMap(count);
    std::uint32_t written = 0;
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (++written > count) {
            refuse("a table changed while it was encoded");
        }

        const int top = lua_gettop(L);
        writeValue(L, top - 1, encoding, depth);
        writeValue(L, top, encoding, depth);
        lua_pop(L, 1);
    }

    if (written != count) {
        refuse("a table changed while it was encoded");
    }
}

} // namespace haylen::lua::net
