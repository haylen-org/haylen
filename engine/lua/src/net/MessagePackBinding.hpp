#pragma once

#include <array>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "net/MessagePackCodec.hpp"

struct lua_State;

namespace haylen::lua::net {

// Adds the MessagePack functions to `haylen.net`: `encodeMessagePack` and `decodeMessagePack` on the frame thread, `decodeMessagePackAsync`, which checks the message on the task pool so a large message never holds a frame up, `newMessagePack`, which makes a codec with extensions of its own, and `messagePackTimestamp`, which makes the timestamp of MessagePack. It installs the codec `haylen.MessagePack`, whose methods decode and encode with its extensions, and the timestamp `haylen.MessagePackTimestamp`.
class MessagePackBinding final {
  public:
    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kDecodeOptions{"largeIntegers"};
    static constexpr std::array<std::string_view, 1> kCodecOptions{"extensions"};

    [[nodiscard]] static MessagePackCodec::DecodeOptions readDecodeOptions(const std::optional<lua::Options>& fields);
    [[nodiscard]] static MessagePackCodec::Codec checkCodec(lua_State* L, int index);

    static int encode(lua_State* L, const MessagePackCodec::Codec& codec, int value);
    static int decode(lua_State* L, const MessagePackCodec::Codec& codec, int bytes);
    static int decodeAsync(lua_State* L, int codec, int bytes);

    static int encodeMessagePack(lua_State* L);
    static int decodeMessagePack(lua_State* L);
    static int decodeMessagePackAsync(lua_State* L);
    static int newMessagePack(lua_State* L);
    static int messagePackTimestamp(lua_State* L);

    static int codecEncode(lua_State* L);
    static int codecDecode(lua_State* L);
    static int codecDecodeAsync(lua_State* L);

    static int getSeconds(lua_State* L);
    static int getNanoseconds(lua_State* L);
    static int timestampEqual(lua_State* L);
    static int timestampLess(lua_State* L);
    static int timestampLessOrEqual(lua_State* L);
    static int timestampToString(lua_State* L);
};

} // namespace haylen::lua::net
