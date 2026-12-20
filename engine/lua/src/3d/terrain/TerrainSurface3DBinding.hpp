#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/terrain/TerrainSurface3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::terrain3d::TerrainSurface3D> {
    static constexpr const char* kName = "haylen.TerrainSurface3D";
    using Storage = haylen::terrain3d::TerrainSurface3D;
};

} // namespace haylen::lua

namespace haylen::lua::terrain3d {

// Installs the `TerrainSurface3D` class of `haylen.terrain3d`, which paints a terrain with the terrain surface shader of the engine.
class TerrainSurface3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newSurface` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kFields{"layers", "blendDepth", "slopeStart", "slopeFinish", "farStart", "farFinish", "farScale", "stochasticCell"};
    static constexpr std::array<std::string_view, 4> kLayerFields{"tile", "roughness", "metallic", "normalStrength"};

    // Makes a surface with `newSurface({layers, blendDepth, slopeStart, slopeFinish, farStart, farFinish, farScale, stochasticCell})`, whose layers are tables `{tile, roughness, metallic, normalStrength}` in the order of the paint layers.
    static int newSurface(lua_State* L);
    [[nodiscard]] static haylen::terrain3d::TerrainSurface3D::Options readOptions(lua_State* L, int index, haylen::terrain3d::TerrainSurface3D::Options options);
    static void readLayers(lua_State* L, haylen::terrain3d::TerrainSurface3D::Options& options);

    // Writes the weights of a terrain and the uniforms of the surface into a material with `surface:update(terrain, material)`.
    static int update(lua_State* L);

    // Sets the options with `surface:setOptions(options)`, which take the fields of `newSurface`.
    static int setOptions(lua_State* L);
    static int lowWeights(lua_State* L);
    static int highWeights(lua_State* L);
};

} // namespace haylen::lua::terrain3d
