#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/math/WaveSpectrum3D.hpp"

namespace haylen::lua {

template <> struct Type<haylen::math::WaveSpectrum3D> {
    static constexpr const char* kName = "haylen.WaveSpectrum3D";
    using Storage = haylen::math::WaveSpectrum3D;
};

} // namespace haylen::lua

namespace haylen::lua::math {

// Installs the `WaveSpectrum3D` class of `haylen.math`, the sea that a wind raises, whose long waves the physics and a renderer take.
class WaveSpectrum3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `waveSpectrum3d` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Reads the sea at the index: a `WaveSpectrum3D` or the table of its options.
    [[nodiscard]] static haylen::math::WaveSpectrum3D read(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 7> kFields{"direction", "windSpeed", "fetch", "spread", "choppiness", "height", "seed"};

    static int create(lua_State* L);
    static int getWaves(lua_State* L);
    template <auto Getter> static int getNumber(lua_State* L);
};

} // namespace haylen::lua::math
