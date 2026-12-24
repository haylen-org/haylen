#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics::ExternalTexture> {
    static constexpr const char* kName = "haylen.ExternalTexture";
    using Storage = std::shared_ptr<haylen::graphics::ExternalTexture>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Installs the `ExternalTexture` class, the texture that a producer outside the app fills, such as a native video stream of a plugin, which keeps its texture current and announces every frame.
class ExternalTextureBinding final {
  public:
    // What `texture:on` listens to.
    enum class Event : std::uint8_t {
        Frame,
    };

    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kListenerOptions{"owner"};

    static int getTexture(lua_State* L);
    static int getWidth(lua_State* L);
    static int getHeight(lua_State* L);
    static int getFrameCount(lua_State* L);
    static int getCopiedFrameCount(lua_State* L);
    static int getTimestamp(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::lua::graphics::ExternalTextureBinding::Event> : EnumTable<haylen::lua::graphics::ExternalTextureBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"frame", Value::Frame}}};
};

} // namespace haylen::core
