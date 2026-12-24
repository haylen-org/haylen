#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::navigation3d::Agent3D> {
    static constexpr const char* kName = "haylen.Agent3D";
    using Storage = haylen::navigation3d::Agent3D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation3d {

// Installs the `Agent3D` class of `haylen.navigation3d`, which sends the nodes with an `agent3d` component over the meshes of their world, and gives the worlds of nodes their meshes.
class Agent3DBinding final {
  public:
    // What `agent:on` listens to.
    enum class Event : std::uint8_t {
        Arrive,
        Link,
    };

    static void install(lua_State* L);

    // Returns the agent of an `agent3d` component with `agent(component)`.
    static int create(lua_State* L);

    // Gives a world a mesh with `setMesh(world, mesh[, {name, origin, maxAgents, maxAgentRadius, pathBudget}])` and returns the crowd of its agents, or takes the mesh of the name out of the world with a nil mesh.
    static int setMesh(lua_State* L);

    // Return the mesh of a world and the crowd of its agents with `mesh(world[, name])` and `crowd(world[, name])`, or nil.
    static int findMesh(lua_State* L);
    static int findCrowd(lua_State* L);

    // Returns the place in the world of the zero of the mesh of a name with `meshOrigin(world[, name])`, or nil.
    static int findMeshOrigin(lua_State* L);

  private:
    static void pushCrowd(lua_State* L, const std::shared_ptr<haylen::navigation3d::NavMesh3D>& mesh, const std::shared_ptr<haylen::navigation3d::Crowd3D>& crowd);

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

} // namespace haylen::lua::navigation3d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::navigation3d::Agent3DBinding::Event> : EnumTable<haylen::lua::navigation3d::Agent3DBinding::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"arrive", Value::Arrive}, {"link", Value::Link}}};
};

} // namespace haylen::core
