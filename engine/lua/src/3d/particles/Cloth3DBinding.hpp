#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::Cloth3D> {
    static constexpr const char* kName = "haylen.Cloth3D";
    using Storage = std::shared_ptr<haylen::particles3d::Cloth3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `Cloth3D` class of `haylen.particles3d`, a cloth for the eyes alone whose mesh takes a new shape in every update.
class Cloth3DBinding final {
  public:
    static void install(lua_State* L);
    static int newCloth(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 20> kFields{"pinned", "pinnedBox", "position", "rotation", "simulation", "substeps", "iterations", "stiffness", "foldStiffness", "selfCollision", "damping", "drag", "gravity", "wind", "gusts", "gustLength", "thickness", "friction", "box", "motion"};
    static constexpr std::array<std::string_view, 4> kObstacleFields{"position", "tip", "radius", "velocity"};

    static int setPose(lua_State* L);
    static int setObstacles(lua_State* L);
    static int getMesh(lua_State* L);
};

} // namespace haylen::lua::particles3d
