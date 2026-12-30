#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::lua::lighting2d {

// Installs `haylen.lighting2d` with the `Light2D` and `Occluder2D` classes, the helpers that build occluders from physics bodies and Tiled maps, the queries `illuminate` and `illuminateNodes`, the falloff curve of lights without a texture and the `flicker` function that animates light intensities.
class Lighting2DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFlickerFields{"speed", "amount", "seed"};

    static int flicker(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::lighting2d
