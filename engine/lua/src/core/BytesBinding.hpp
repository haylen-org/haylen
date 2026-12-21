#pragma once

#include <array>
#include <concepts>
#include <string_view>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::core::ByteWriter> {
    static constexpr const char* kName = "haylen.ByteWriter";
    using Storage = haylen::core::ByteWriter;
};

template <> struct Type<haylen::core::ByteReader> {
    static constexpr const char* kName = "haylen.ByteReader";
    using Storage = haylen::core::ByteReader;
};

} // namespace haylen::lua

namespace haylen::lua::core {

// Installs the `ByteWriter` and `ByteReader` classes of `haylen.collections`, which build and read binary messages field by field, such as the messages of a game server, without a string for each field.
class BytesBinding final {
  public:
    static void install(lua_State* L);

    // Makes a writer with `collections.newByteWriter({order = 'little' or 'big'})`.
    static int newByteWriter(lua_State* L);

    // Makes a reader of a string with `collections.newByteReader(data, {order = 'little' or 'big'})`, which keeps the string alive while it reads it.
    static int newByteReader(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kOptions{"order"};

    [[nodiscard]] static haylen::core::ByteOrder readOrder(lua_State* L, int index);

    template <std::integral T> static int writeInteger(lua_State* L);
    template <std::integral T> static int readInteger(lua_State* L);
    static int writeF32(lua_State* L);
    static int writeF64(lua_State* L);
    static int writeVarint(lua_State* L);
    static int writeSignedVarint(lua_State* L);
    static int writeBytes(lua_State* L);
    static int clear(lua_State* L);
    static int toString(lua_State* L);
    static int getWriterSize(lua_State* L);
    static int readF32(lua_State* L);
    static int readF64(lua_State* L);
    static int readVarint(lua_State* L);
    static int readSignedVarint(lua_State* L);
    static int readBytes(lua_State* L);
    static int skip(lua_State* L);
    static int seek(lua_State* L);
    static int getPosition(lua_State* L);
    static int getRemaining(lua_State* L);
    static int getReaderSize(lua_State* L);
};

} // namespace haylen::lua::core
