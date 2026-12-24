#pragma once

#include "3d/navigation/ScriptedCrowd3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::navigation3d::ScriptedCrowd3D> {
    static constexpr const char* kName = "haylen.Crowd3D";
    using Storage = lua::navigation3d::ScriptedCrowd3D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation3d {

// Installs the `Crowd3D` class: agents that walk a navigation mesh together, with reads and writes of every agent at once in float buffers.
class Crowd3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a crowd with `newCrowd(mesh[, options])`.
    static int create(lua_State* L);

    // Pushes the table `{agent, link, kind, start, end}` of an agent that reached a link.
    static void pushLinkEntry(lua_State* L, const haylen::navigation3d::Crowd3D::LinkEntry& entry);

  private:
    [[nodiscard]] static ScriptedCrowd3D& checkSelf(lua_State* L);
    [[nodiscard]] static haylen::navigation3d::Crowd3D::AgentId checkAgent(lua_State* L, int index);

    // Reads the options that the table at the index names over the ones given, with their filter shared in the crowd.
    [[nodiscard]] static haylen::navigation3d::Crowd3D::AgentOptions readAgent(lua_State* L, const lua::Options& fields, haylen::navigation3d::Crowd3D& crowd, int index, haylen::navigation3d::Crowd3D::AgentOptions options);

    // C++ and plugins reach the crowd of a script as an object of the registered type `Crowd3D`, and a script holds a crowd that a plugin hands out as one of its own.
    [[nodiscard]] static lua::RegisteredObjects::Object findObject(lua_State* L, int index);
    [[nodiscard]] static HaylenInstance readObject(lua_State* L, int index);
    static void pushObject(lua_State* L, const void* object);

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &findObject, .read = &readObject, .push = &pushObject};

    static int addAgent(lua_State* L);
    static int setAgent(lua_State* L);
    static int agentOptions(lua_State* L);
    static int setFilter(lua_State* L);
    static int removeAgent(lua_State* L);
    static int hasAgent(lua_State* L);
    static int setTarget(lua_State* L);
    static int setTargets(lua_State* L);
    static int setVelocity(lua_State* L);
    static int clearTarget(lua_State* L);
    static int setPosition(lua_State* L);
    static int completeLink(lua_State* L);
    static int step(lua_State* L);
    static int position(lua_State* L);
    static int velocity(lua_State* L);
    static int state(lua_State* L);
    static int partial(lua_State* L);
    static int target(lua_State* L);
    static int readPositions(lua_State* L);
    static int readVelocities(lua_State* L);
    static int linkEntries(lua_State* L);
    static int agents(lua_State* L);
    static int count(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::navigation3d
