#include "core/BytesBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::core {

haylen::core::ByteOrder BytesBinding::readOrder(lua_State* L, int index) {
    haylen::core::ByteOrder order = haylen::core::ByteOrder::Little;
    if (lua_isnoneornil(L, index)) {
        return order;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kOptions});
    fields.read("order", order);
    return order;
}

int BytesBinding::newByteWriter(lua_State* L) {
    lua::Userdata::emplace<haylen::core::ByteWriter>(L, readOrder(L, 1));
    return 1;
}

int BytesBinding::newByteReader(lua_State* L) {
    const std::string_view data = lua::Stack::read<std::string_view>(L, 1);
    const haylen::core::ByteOrder order = readOrder(L, 2);
    lua::Userdata::emplace<haylen::core::ByteReader>(L, std::as_bytes(std::span(data.data(), data.size())), order);

    // The reader points into the string, which its user value keeps alive and which Lua never moves.
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

// A value that does not fit in the width raises an error, except at 64 bits, where every Lua integer writes its bits, so an unsigned value above `math.maxinteger` round-trips as the negative integer that holds its bits.
template <std::integral T> int BytesBinding::writeInteger(lua_State* L) {
    haylen::core::ByteWriter& writer = lua::Userdata::check<haylen::core::ByteWriter>(L, 1);
    const lua_Integer value = luaL_checkinteger(L, 2);
    if (sizeof(T) < sizeof(lua_Integer) && !std::in_range<T>(value)) {
        const std::string_view kind = std::is_signed_v<T> ? "a signed" : "an unsigned";
        throw std::invalid_argument(std::format("The value {} does not fit in {} integer of {} bits.", value, kind, 8 * sizeof(T)));
    }

    writer.writeInteger(static_cast<T>(value));
    return 0;
}

template <std::integral T> int BytesBinding::readInteger(lua_State* L) {
    haylen::core::ByteReader& reader = lua::Userdata::check<haylen::core::ByteReader>(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(reader.readInteger<T>()));
    return 1;
}

int BytesBinding::writeF32(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteWriter>(L, 1).writeFloat(static_cast<float>(luaL_checknumber(L, 2)));
    return 0;
}

int BytesBinding::writeF64(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteWriter>(L, 1).writeDouble(luaL_checknumber(L, 2));
    return 0;
}

int BytesBinding::writeVarint(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteWriter>(L, 1).writeVarint(static_cast<std::uint64_t>(luaL_checkinteger(L, 2)));
    return 0;
}

int BytesBinding::writeSignedVarint(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteWriter>(L, 1).writeSignedVarint(luaL_checkinteger(L, 2));
    return 0;
}

int BytesBinding::writeBytes(lua_State* L) {
    haylen::core::ByteWriter& writer = lua::Userdata::check<haylen::core::ByteWriter>(L, 1);
    const std::string_view data = lua::Stack::read<std::string_view>(L, 2);
    writer.writeBytes(std::as_bytes(std::span(data.data(), data.size())));
    return 0;
}

int BytesBinding::clear(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteWriter>(L, 1).clear();
    return 0;
}

int BytesBinding::toString(lua_State* L) {
    const std::span<const std::byte> bytes = lua::Userdata::check<haylen::core::ByteWriter>(L, 1).getBytes();
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

int BytesBinding::getWriterSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::ByteWriter>(L, 1).size());
    return 1;
}

int BytesBinding::readF32(lua_State* L) {
    lua_pushnumber(L, static_cast<lua_Number>(lua::Userdata::check<haylen::core::ByteReader>(L, 1).readFloat()));
    return 1;
}

int BytesBinding::readF64(lua_State* L) {
    lua_pushnumber(L, lua::Userdata::check<haylen::core::ByteReader>(L, 1).readDouble());
    return 1;
}

int BytesBinding::readVarint(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::core::ByteReader>(L, 1).readVarint()));
    return 1;
}

int BytesBinding::readSignedVarint(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<haylen::core::ByteReader>(L, 1).readSignedVarint());
    return 1;
}

int BytesBinding::readBytes(lua_State* L) {
    haylen::core::ByteReader& reader = lua::Userdata::check<haylen::core::ByteReader>(L, 1);
    const std::span<const std::byte> bytes = reader.readBytes(lua::Stack::read<std::size_t>(L, 2));
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

int BytesBinding::skip(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteReader>(L, 1).skip(lua::Stack::read<std::size_t>(L, 2));
    return 0;
}

int BytesBinding::seek(lua_State* L) {
    lua::Userdata::check<haylen::core::ByteReader>(L, 1).setPosition(lua::Stack::read<std::size_t>(L, 2));
    return 0;
}

int BytesBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::ByteReader>(L, 1).getPosition());
    return 1;
}

int BytesBinding::getRemaining(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::ByteReader>(L, 1).getRemaining());
    return 1;
}

int BytesBinding::getReaderSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::ByteReader>(L, 1).size());
    return 1;
}

void BytesBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::core::ByteWriter> writer(L);
    writer.function("writeU8", &lua::Binding::native<&writeInteger<std::uint8_t>>).function("writeU16", &lua::Binding::native<&writeInteger<std::uint16_t>>).function("writeU32", &lua::Binding::native<&writeInteger<std::uint32_t>>).function("writeU64", &lua::Binding::native<&writeInteger<std::uint64_t>>);
    writer.function("writeI8", &lua::Binding::native<&writeInteger<std::int8_t>>).function("writeI16", &lua::Binding::native<&writeInteger<std::int16_t>>).function("writeI32", &lua::Binding::native<&writeInteger<std::int32_t>>).function("writeI64", &lua::Binding::native<&writeInteger<std::int64_t>>);
    writer.function("writeF32", &lua::Binding::native<&writeF32>).function("writeF64", &lua::Binding::native<&writeF64>).function("writeVarint", &lua::Binding::native<&writeVarint>).function("writeSignedVarint", &lua::Binding::native<&writeSignedVarint>).function("writeBytes", &lua::Binding::native<&writeBytes>);
    writer.function("clear", &lua::Binding::native<&clear>).function("toString", &lua::Binding::native<&toString>).property("size", &lua::Binding::native<&getWriterSize>).install();

    lua::ClassBuilder<haylen::core::ByteReader> reader(L);
    reader.function("readU8", &lua::Binding::native<&readInteger<std::uint8_t>>).function("readU16", &lua::Binding::native<&readInteger<std::uint16_t>>).function("readU32", &lua::Binding::native<&readInteger<std::uint32_t>>).function("readU64", &lua::Binding::native<&readInteger<std::uint64_t>>);
    reader.function("readI8", &lua::Binding::native<&readInteger<std::int8_t>>).function("readI16", &lua::Binding::native<&readInteger<std::int16_t>>).function("readI32", &lua::Binding::native<&readInteger<std::int32_t>>).function("readI64", &lua::Binding::native<&readInteger<std::int64_t>>);
    reader.function("readF32", &lua::Binding::native<&readF32>).function("readF64", &lua::Binding::native<&readF64>).function("readVarint", &lua::Binding::native<&readVarint>).function("readSignedVarint", &lua::Binding::native<&readSignedVarint>).function("readBytes", &lua::Binding::native<&readBytes>);
    reader.function("skip", &lua::Binding::native<&skip>).function("seek", &lua::Binding::native<&seek>).property("position", &lua::Binding::native<&getPosition>).property("remaining", &lua::Binding::native<&getRemaining>).property("size", &lua::Binding::native<&getReaderSize>).install();
}

} // namespace haylen::lua::core
