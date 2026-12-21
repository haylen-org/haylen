#pragma once

#include <lua.hpp>
#include <memory>

#include "haylen/core/SnapshotPartProvider.hpp"

namespace haylen::lua::core {

// Installs `haylen.snapshots`, the parts of the state of a simulation that a network model saves at every step, takes back to a step and compares between machines: parts that scripts write as tables of methods, objects of the engine that keep their own states, such as a timer scheduler, the plain tables of the state of the game that the app marks, the hashes of each step, the report of a desync and the mark of the steps that play again.
class SnapshotsBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
    static int add(lua_State* L);
    static int addTable(lua_State* L);
    static int save(lua_State* L);
    static int restore(lua_State* L);
    static int discard(lua_State* L);
    static int hasStep(lua_State* L);
    static int hash(lua_State* L);
    static int hashes(lua_State* L);
    static int compare(lua_State* L);
    static int setResimulating(lua_State* L);
    static int resimulating(lua_State* L);
    static int setSimulating(lua_State* L);
    static int simulating(lua_State* L);

    // Adds the part that the binding made from the arguments with the owner of the options at index 3 and pushes its connection.
    static int addPart(lua_State* L, std::unique_ptr<haylen::core::SnapshotPartProvider> part);
};

} // namespace haylen::lua::core
