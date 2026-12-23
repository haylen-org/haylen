#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::core {
class MessagePackWriter;
}

namespace haylen::lua::net {

// The extensions of MessagePack of one codec that `net.newMessagePack` makes, the userdata `haylen.MessagePack`, each a type from -128 to 127 with a function that decodes the bytes of the type into a value, a function that encodes the values of a metatable into bytes, or both. The functions and the metatables live in the user value of the codec, so a function that refers back to the codec never keeps it alive, and two codecs with the same type never meet. An extension of type -1 decodes the timestamps of its codec instead of the engine.
class MessagePackExtensions final {
  public:
    // Reads the list of extensions at index into the codec at `codec`, which is new and holds none. Throws `std::invalid_argument` for an entry without a function, for a type out of range and for a type or a metatable that two entries name.
    void read(lua_State* L, int codec, int list);

    [[nodiscard]] bool decodes(std::int8_t type) const noexcept {
        return decoders.test(toIndex(type));
    }

    // Pushes the value that the extension of the type decodes from the bytes and returns `true`, or pushes nothing and returns `false` when no extension of the codec decodes the type.
    [[nodiscard]] bool pushDecoded(lua_State* L, int codec, std::int8_t type, std::span<const std::byte> bytes) const;

    // Writes the value at index as the extension that encodes the values of its metatable and returns `true`, or writes nothing and returns `false` when no extension of the codec encodes it.
    [[nodiscard]] bool write(lua_State* L, int codec, int index, haylen::core::MessagePackWriter& writer) const;

  private:
    static constexpr std::array<std::string_view, 4> kEntryOptions{"type", "decode", "encode", "metatable"};
    static constexpr const char* kDecoders = "decoders";
    static constexpr const char* kEncoders = "encoders";
    static constexpr const char* kTypes = "types";

    [[nodiscard]] static std::size_t toIndex(std::int8_t type) noexcept {
        return static_cast<std::uint8_t>(type);
    }

    void readEntry(lua_State* L, int tables, int entry);

    std::bitset<256> decoders;
    std::size_t encoders = 0;
};

} // namespace haylen::lua::net

namespace haylen::lua {

template <> struct Type<net::MessagePackExtensions> {
    static constexpr const char* kName = "haylen.MessagePack";
    using Storage = net::MessagePackExtensions;
};

} // namespace haylen::lua
