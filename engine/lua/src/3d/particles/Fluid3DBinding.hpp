#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::Fluid3D> {
    static constexpr const char* kName = "haylen.Fluid3D";
    using Storage = std::shared_ptr<haylen::particles3d::Fluid3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `Fluid3D` class of `haylen.particles3d`, a liquid of particles with its surface as a mesh.
class Fluid3DBinding final {
  public:
    static void install(lua_State* L);
    static int newFluid(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 12> kFields{"box", "radius", "method", "simulation", "iterations", "viscosity", "friction", "restitution", "gravity", "maxSpeed", "maxParticles", "maxTriangles"};
    static constexpr std::array<std::string_view, 3> kObstacleFields{"position", "radius", "velocity"};

    static int spawn(lua_State* L);
    static int fill(lua_State* L);
    static int setObstacles(lua_State* L);
    static int getMesh(lua_State* L);
    static int getRadius(lua_State* L);
    static int getMethod(lua_State* L);
};

} // namespace haylen::lua::particles3d
