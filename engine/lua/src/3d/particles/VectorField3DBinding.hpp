#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/particles/VectorField3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::VectorField3D> {
    static constexpr const char* kName = "haylen.VectorField3D";
    using Storage = std::shared_ptr<haylen::particles3d::VectorField3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `VectorField3D` class of `haylen.particles3d`, the vectors over a box that push particles or carry them along.
class VectorField3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a vector field with `newVectorField({width, height, depth, area, values, sample})`, from the vectors of `values` or from the function `sample`, which takes the place of each sample and returns its vector as three numbers.
    static int newVectorField(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kFields{"width", "height", "depth", "area", "values", "sample"};

    static int valueAt(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int depth(lua_State* L);
    static int area(lua_State* L);
};

} // namespace haylen::lua::particles3d
