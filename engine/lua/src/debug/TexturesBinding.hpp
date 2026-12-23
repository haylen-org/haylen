#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::lua::debug {

// Adds the textures on the GPU to `haylen.debug`: their list, and the texture window with the texture that it shows.
class TexturesBinding final {
  public:
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kDisplayFields{"channels", "high", "layer", "low", "mipLevel"};

    static int textures(lua_State* L);
    static int showTexture(lua_State* L);
    static int setTexturesVisible(lua_State* L);
    static int texturesVisible(lua_State* L);
};

} // namespace haylen::lua::debug
