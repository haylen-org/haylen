#pragma once

#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/platform/EmbeddedRecording.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::platform::EmbeddedRecording> {
    static constexpr const char* kName = "haylen.EmbeddedRecording";
    using Storage = std::shared_ptr<haylen::platform::EmbeddedRecording>;
};

} // namespace haylen::lua

namespace haylen::lua::platform {

// Installs the `EmbeddedRecording` class of `haylen.embedded`, the input of an embedded app that `runtime:stopRecording()` returns and `runtime:playAsync(recording)` plays.
class EmbeddedRecordingBinding final {
  public:
    static void install(lua_State* L);

    // Reads the bytes of a recording with `embedded.decodeRecording(bytes)`.
    static int decode(lua_State* L);

  private:
    static int encode(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int frames(lua_State* L);
    static int duration(lua_State* L);
};

} // namespace haylen::lua::platform
