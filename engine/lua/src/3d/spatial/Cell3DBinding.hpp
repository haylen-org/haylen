#pragma once

#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua::spatial3d {

// Passes the cells of grids of 3D to and from Lua, where each one is a vector of whole numbers, so an app adds the normal of a hit to its cell to reach the one in front of it.
class Cell3DBinding final {
  public:
    // Throws `std::invalid_argument` for a coordinate with a fraction or past `haylen::spatial3d::Cell3D::kMaxCoordinate`.
    [[nodiscard]] static haylen::spatial3d::Cell3D of(haylen::math::Vec3 value);
    [[nodiscard]] static haylen::spatial3d::Cell3D read(lua_State* L, int index);
    static void push(lua_State* L, const haylen::spatial3d::Cell3D& cell);

  private:
    [[nodiscard]] static int toCoordinate(float value);
};

} // namespace haylen::lua::spatial3d
