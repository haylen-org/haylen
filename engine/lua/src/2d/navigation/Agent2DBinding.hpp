#pragma once

#include <memory>

#include "haylen/2d/navigation/Agent2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::navigation2d::Agent2D> {
    static constexpr const char* kName = "haylen.Agent2D";
    using Storage = haylen::navigation2d::Agent2D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

// Installs the `Agent2D` class of `haylen.navigation2d`, which sends the nodes with an `agent2d` component over the meshes of their world, and gives the worlds of nodes their meshes.
class Agent2DBinding final {
  public:
    static void install(lua_State* L);

    // Returns the agent of an `agent2d` component with `agent(component)`.
    static int create(lua_State* L);

    // Gives a world a mesh with `setMesh(world, mesh[, {name, maxAgents, maxAgentRadius, pathBudget}])` and returns the crowd of its agents, or takes the mesh of the name out of the world with a nil mesh.
    static int setMesh(lua_State* L);

    // Return the mesh of a world and the crowd of its agents with `mesh(world[, name])` and `crowd(world[, name])`, or nil.
    static int findMesh(lua_State* L);
    static int findCrowd(lua_State* L);

  private:
    static void pushCrowd(lua_State* L, const std::shared_ptr<haylen::navigation2d::NavMesh2D>& mesh, const std::shared_ptr<haylen::navigation2d::Crowd2D>& crowd);

    static int getComponent(lua_State* L);
    static int walkTo(lua_State* L);
    static int steer(lua_State* L);
    static int stop(lua_State* L);
    static int completeLink(lua_State* L);
    static int getTarget(lua_State* L);
    static int getVelocity(lua_State* L);
    static int getState(lua_State* L);
    static int isPartial(lua_State* L);
    static int getFilter(lua_State* L);
    static int setFilter(lua_State* L);
    static int getMesh(lua_State* L);
    static int getCrowd(lua_State* L);
    static int getId(lua_State* L);

    // Hears an agent with `on(event, listener[, {owner}])`, where the event is `arrive`, with `{position, partial}`, or `link`, with `{agent, link, kind, start, end}`.
    static int on(lua_State* L);
};

} // namespace haylen::lua::navigation2d
