#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "net/MessagePackCodec.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua::net {

// Adds the MessagePack functions to `haylen.net`: `encodeMessagePack` and `decodeMessagePack` on the frame thread, `decodeMessagePackAsync`, which checks the message on the task pool so a large message never holds a frame up, and `addMessagePackExtension`, which adds the decoder and the encoder of an extension type.
class MessagePackBinding final {
  public:
    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kDecodeOptions{"largeIntegers"};
    static constexpr std::array<std::string_view, 4> kExtensionOptions{"decode", "encode", "metatable", "owner"};

    [[nodiscard]] static MessagePackExtensions& getExtensions(haylen::core::Engine& engine);
    [[nodiscard]] static MessagePackCodec::DecodeOptions readDecodeOptions(const std::optional<lua::Options>& fields);

    static int encodeMessagePack(lua_State* L);
    static int decodeMessagePack(lua_State* L);
    static int decodeMessagePackAsync(lua_State* L);
    static int addMessagePackExtension(lua_State* L);
};

} // namespace haylen::lua::net
