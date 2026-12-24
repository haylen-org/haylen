#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/2d/navigation/Avoidance2D.hpp"

namespace haylen::lua::navigation2d {

// Installs the `Avoidance2D` class of `haylen.navigation2d` and its function `newAvoidance`.
class Avoidance2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an avoidance with `newAvoidance([{separation = 0, alignment = 0, cohesion = 0}])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFlockingFields{"separation", "alignment", "cohesion"};
    static constexpr std::array<std::string_view, 8> kAgentFields{"position", "velocity", "radius", "maxSpeed", "neighborDistance", "maxNeighbors", "timeHorizon", "obstacleTimeHorizon"};

    [[nodiscard]] static haylen::navigation2d::Avoidance2D& check(lua_State* L);
    [[nodiscard]] static haylen::navigation2d::Avoidance2D::AgentId readAgentId(lua_State* L);
    static int addAgent(lua_State* L);
    static int removeAgent(lua_State* L);
    static int hasAgent(lua_State* L);
    static int addObstacle(lua_State* L);
    static int clearObstacles(lua_State* L);
    static int position(lua_State* L);
    static int setPosition(lua_State* L);
    static int velocity(lua_State* L);
    static int radius(lua_State* L);
    static int maxSpeed(lua_State* L);
    static int setPreferredVelocity(lua_State* L);
    static int preferredVelocity(lua_State* L);
    static int setTarget(lua_State* L);
    static int clearTarget(lua_State* L);
    static int target(lua_State* L);
    static int step(lua_State* L);
    static int agentCount(lua_State* L);
    template <float haylen::navigation2d::Avoidance2D::Flocking::* Field> static int getFlocking(lua_State* L);
    template <float haylen::navigation2d::Avoidance2D::Flocking::* Field> static int setFlocking(lua_State* L);
};

} // namespace haylen::lua::navigation2d
