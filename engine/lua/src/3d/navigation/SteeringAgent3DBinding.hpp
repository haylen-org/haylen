#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/navigation/SteeringAgent3D.hpp"
#include "haylen/3d/navigation/Wanderer3D.hpp"

namespace haylen::lua::navigation3d {

// Installs the `SteeringAgent3D` class of `haylen.navigation3d` and its function `newSteeringAgent`.
class SteeringAgent3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an agent with `newSteeringAgent({position, velocity, maxSpeed, maxForce, wanderDistance, wanderRadius, wanderJitter, seed})`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kAgentFields{"position", "velocity", "maxSpeed", "maxForce", "wanderDistance", "wanderRadius", "wanderJitter", "seed"};

    [[nodiscard]] static haylen::navigation3d::SteeringAgent3D& check(lua_State* L);
    static int seek(lua_State* L);
    static int flee(lua_State* L);
    static int arrive(lua_State* L);
    static int separation(lua_State* L);
    static int alignment(lua_State* L);
    static int cohesion(lua_State* L);
    static int avoid(lua_State* L);
    static int wander(lua_State* L);
    static int apply(lua_State* L);
    template <float haylen::navigation3d::Wanderer3D::Settings::* Field> static int getWander(lua_State* L);
    template <float haylen::navigation3d::Wanderer3D::Settings::* Field> static int setWander(lua_State* L);
};

} // namespace haylen::lua::navigation3d
