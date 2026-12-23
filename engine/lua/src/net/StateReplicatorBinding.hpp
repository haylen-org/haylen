#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "haylen/net/StateSchema.hpp"
#include "net/ScriptedStateReplicator.hpp"

namespace haylen::lua {

template <> struct Type<lua::net::ScriptedStateReplicator> {
    static constexpr const char* kName = "haylen.StateReplicator";
    using Storage = lua::net::ScriptedStateReplicator;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `StateReplicator` class, the state of the objects of a match that the authority shares with every player, whose types, fields and events go by their names and whose packets are the bytes of strings.
class StateReplicatorBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newStateReplicator` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    using Replicator = haylen::net::StateReplicator;
    using Schema = haylen::net::StateSchema;

    static constexpr std::array<std::string_view, 7> kOptions{"types", "authority", "localPlayer", "packetSize", "history", "extrapolation", "maxObjects"};
    static constexpr std::array<std::string_view, 5> kTypeOptions{"name", "fields", "position", "priority", "radius"};
    static constexpr std::array<std::string_view, 12> kFieldOptions{"name", "kind", "min", "max", "precision", "maxSize", "audience", "writer", "interpolate", "snapDistance", "notify", "initial"};
    static constexpr std::array<std::string_view, 3> kPlayerOptions{"groups", "bytesPerStep", "objects"};
    static constexpr std::array<std::string_view, 4> kObjectOptions{"owner", "groups", "priority", "radius"};

    // Read the tables at the top of the stack.
    [[nodiscard]] static Schema::Field readField(lua_State* L);
    [[nodiscard]] static Schema::Type readType(lua_State* L);

    [[nodiscard]] static Replicator& check(lua_State* L);

    // Reads the object at the index 2 with the name of its field at the index 3.
    [[nodiscard]] static std::pair<std::uint32_t, std::size_t> readObjectField(lua_State* L, const Replicator& replicator);
    [[nodiscard]] static std::size_t findField(const Schema::Type& type, std::string_view name);

    // Reads the names of the fields that a target holds at the index 4, which without any are the fields of the type that it can hold.
    [[nodiscard]] static std::vector<std::size_t> readFields(lua_State* L, const Schema::Type& type, const lua::RegisteredObjects::Object* object);
    static void pushEvent(lua_State* L, const Replicator& replicator, const Replicator::Event& event);
    static void pushEvents(lua_State* L, const Replicator& replicator);

    static int newStateReplicator(lua_State* L);
    static int addPlayer(lua_State* L);
    static int removePlayer(lua_State* L);
    static int hasPlayer(lua_State* L);
    static int setViewpoint(lua_State* L);
    static int setPlayerGroups(lua_State* L);
    static int setBytesPerStep(lua_State* L);
    static int stats(lua_State* L);
    static int addObject(lua_State* L);
    static int removeObject(lua_State* L);
    static int setOwner(lua_State* L);
    static int setGroups(lua_State* L);
    static int hasObject(lua_State* L);
    static int isRelevant(lua_State* L);
    static int isConfirmed(lua_State* L);
    static int objects(lua_State* L);
    static int type(lua_State* L);
    static int owner(lua_State* L);
    static int isWritable(lua_State* L);
    static int setValue(lua_State* L);
    static int value(lua_State* L);
    static int newestValue(lua_State* L);
    static int newestStep(lua_State* L);
    static int valueAt(lua_State* L);
    static int bind(lua_State* L);
    static int unbind(lua_State* L);
    static int capture(lua_State* L);
    static int write(lua_State* L);
    static int read(lua_State* L);
    static int update(lua_State* L);
    static int changeAuthority(lua_State* L);
    static int getAuthority(lua_State* L);
    static int getHash(lua_State* L);
};

} // namespace haylen::lua::net
