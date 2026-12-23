#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/MessagePackReader.hpp"
#include "haylen/core/MessagePackTimestamp.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::core {
class MessagePackWriter;
}

namespace haylen::lua::net {

class MessagePackExtensions;

// Turns MessagePack into Lua values and Lua values into MessagePack directly, without a JSON value between them, so maps keep keys of any type, integers keep all their 64 bits, the timestamps of MessagePack become `haylen.MessagePackTimestamp` values and the extensions of a codec decode and encode their own values.
class MessagePackCodec final {
  public:
    // What a decode does with an unsigned integer above `math.maxinteger`, which no Lua integer holds: refuse the message with an error that names the integer, or read the signed integer of the same 64 bits.
    enum class LargeIntegers : std::uint8_t {
        Refuse,
        Signed,
    };

    struct DecodeOptions {
        LargeIntegers largeIntegers = LargeIntegers::Refuse;
    };

    // The extensions of a codec of `net.newMessagePack` and the index of its userdata on the stack, or none for the functions of the module, which decode and encode without extensions.
    struct Codec {
        const MessagePackExtensions* extensions = nullptr;
        int index = 0;
    };

    // Pushes the value of a message that `core::MessagePack::validate` accepted, so its structure, its counts and its depth hold. Throws `std::invalid_argument` for what only the values of the message tell, such as a large integer that the options refuse, a map key that a Lua table cannot hold or an extension that no extension of the codec decodes.
    static void push(lua_State* L, std::span<const std::byte> bytes, const Codec& codec, const DecodeOptions& options);

    // Writes the Lua value at index. Throws `std::invalid_argument` with `The value cannot be encoded as MessagePack: <reason>.`.
    static void write(lua_State* L, int index, const Codec& codec, haylen::core::MessagePackWriter& writer);

  private:
    static constexpr int kMaxDepth = 128;

    struct Decoding {
        haylen::core::MessagePackReader& reader;
        const Codec& codec;
        const DecodeOptions& options;
    };

    struct Encoding {
        const Codec& codec;
        haylen::core::MessagePackWriter& writer;
    };

    static void pushValue(lua_State* L, const Decoding& decoding);
    static void pushExtension(lua_State* L, const Decoding& decoding, const haylen::core::MessagePackReader::Value& value);
    static void pushArray(lua_State* L, const Decoding& decoding, std::uint32_t count);
    static void pushMap(lua_State* L, const Decoding& decoding, std::uint32_t count);

    static void writeValue(lua_State* L, int index, const Encoding& encoding, int depth);
    static void writeTable(lua_State* L, int table, const Encoding& encoding, int depth);
    [[nodiscard]] static bool writeExtension(lua_State* L, int index, const Encoding& encoding);
    [[noreturn]] static void refuse(const char* reason);
};

} // namespace haylen::lua::net

namespace haylen::lua {

template <> struct Type<haylen::core::MessagePackTimestamp> {
    static constexpr const char* kName = "haylen.MessagePackTimestamp";
    using Storage = haylen::core::MessagePackTimestamp;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::net::MessagePackCodec::LargeIntegers> : EnumTable<haylen::lua::net::MessagePackCodec::LargeIntegers> {
    static constexpr std::array<Entry, 2> kNames{{{"refuse", Value::Refuse}, {"signed", Value::Signed}}};
};

} // namespace haylen::core
