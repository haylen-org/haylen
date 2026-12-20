#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"

namespace haylen::lua {

template <> struct Type<haylen::math::GerstnerWaves3D> {
    static constexpr const char* kName = "haylen.GerstnerWaves3D";
    using Storage = haylen::math::GerstnerWaves3D;
};

} // namespace haylen::lua

namespace haylen::lua::math {

// Installs the `GerstnerWaves3D` class of `haylen.math`, the waves of a surface of water that the physics floats bodies on and a renderer draws.
class GerstnerWaves3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `gerstnerWaves3d` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Reads waves at the index: a `GerstnerWaves3D` or a list of tables `{direction, wavelength, amplitude, steepness, phase}`.
    [[nodiscard]] static haylen::math::GerstnerWaves3D read(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 5> kWaveFields{"direction", "wavelength", "amplitude", "steepness", "phase"};
    static constexpr std::array<std::string_view, 8> kGridFields{"columns", "rows", "x", "z", "step", "time", "positions", "normals"};

    // The most points along each side of a grid of the sea.
    static constexpr std::size_t kMaxGridSide = 4096;

    static int create(lua_State* L);
    static int sample(lua_State* L);
    static int getDisplacement(lua_State* L);
    static int sampleGrid(lua_State* L);
    [[nodiscard]] static std::shared_ptr<haylen::core::FloatBuffer> readInto(lua_State* L, const char* key, std::size_t floats);
    static int getMaxHeight(lua_State* L);
    static int getWaveCount(lua_State* L);
};

} // namespace haylen::lua::math
