#pragma once

#include <lua.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::navigation {

// Binds the graph of waypoints of one dimension, whose points Lua names with integer ids. `Scripted` holds the `graph` of the dimension and its `search`, such as `ScriptedGraph2D`, and its `Type` gives the name of the Lua type.
template <typename Scripted> class NavGraphBinding final {
  public:
    static void install(lua_State* L);

    // Makes an empty graph for `newGraph` of the module of the dimension.
    static int create(lua_State* L);

  private:
    using Graph = decltype(Scripted::graph);
    using Position = typename Graph::Position;

    static constexpr std::array<std::string_view, 1> kClosestFields{"includeDisabled"};
    static constexpr std::array<std::string_view, 1> kConnectFields{"bidirectional"};

    [[nodiscard]] static Graph& check(lua_State* L);
    [[nodiscard]] static std::int64_t readId(lua_State* L, int index);
    static void pushIds(lua_State* L, std::span<const std::int64_t> ids);

    static int addPoint(lua_State* L);
    static int removePoint(lua_State* L);
    static int hasPoint(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getWeight(lua_State* L);
    static int setWeight(lua_State* L);
    static int isEnabled(lua_State* L);
    static int setEnabled(lua_State* L);
    [[nodiscard]] static typename Graph::ConnectOptions readConnectOptions(lua_State* L, int index);
    static int connect(lua_State* L);
    static int disconnect(lua_State* L);
    static int isConnected(lua_State* L);
    static int neighbors(lua_State* L);
    static int points(lua_State* L);
    static int closestPoint(lua_State* L);
    static int findPath(lua_State* L);
    static int distances(lua_State* L);
    static int clear(lua_State* L);
    static int size(lua_State* L);
};

template <typename Scripted> typename NavGraphBinding<Scripted>::Graph& NavGraphBinding<Scripted>::check(lua_State* L) {
    return lua::Userdata::check<Scripted>(L, 1).graph;
}

template <typename Scripted> std::int64_t NavGraphBinding<Scripted>::readId(lua_State* L, int index) {
    return lua::Stack::read<std::int64_t>(L, index);
}

template <typename Scripted> void NavGraphBinding<Scripted>::pushIds(lua_State* L, std::span<const std::int64_t> ids) {
    lua_createtable(L, static_cast<int>(ids.size()), 0);
    for (std::size_t index = 0; index < ids.size(); ++index) {
        lua_pushinteger(L, static_cast<lua_Integer>(ids[index]));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

template <typename Scripted> int NavGraphBinding<Scripted>::create(lua_State* L) {
    lua::Userdata::emplace<Scripted>(L);
    return 1;
}

// Adds or moves a point with `addPoint(id, position[, weight])`.
template <typename Scripted> int NavGraphBinding<Scripted>::addPoint(lua_State* L) {
    const float weight = lua_isnoneornil(L, 4) ? 1.0F : lua::Stack::read<float>(L, 4);
    check(L).addPoint(readId(L, 2), lua::Stack::read<Position>(L, 3), weight);
    return 0;
}

template <typename Scripted> int NavGraphBinding<Scripted>::removePoint(lua_State* L) {
    lua::Stack::push(L, check(L).removePoint(readId(L, 2)));
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::hasPoint(lua_State* L) {
    lua::Stack::push(L, check(L).hasPoint(readId(L, 2)));
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition(readId(L, 2)));
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::setPosition(lua_State* L) {
    check(L).setPosition(readId(L, 2), lua::Stack::read<Position>(L, 3));
    return 0;
}

template <typename Scripted> int NavGraphBinding<Scripted>::getWeight(lua_State* L) {
    lua::Stack::push(L, check(L).getWeight(readId(L, 2)));
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::setWeight(lua_State* L) {
    check(L).setWeight(readId(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

template <typename Scripted> int NavGraphBinding<Scripted>::isEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isEnabled(readId(L, 2)));
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::setEnabled(lua_State* L) {
    check(L).setEnabled(readId(L, 2), lua::Stack::read<bool>(L, 3));
    return 0;
}

template <typename Scripted> typename NavGraphBinding<Scripted>::Graph::ConnectOptions NavGraphBinding<Scripted>::readConnectOptions(lua_State* L, int index) {
    typename Graph::ConnectOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kConnectFields})) {
        fields->read("bidirectional", options.bidirectional);
    }

    return options;
}

// Joins two points with `connect(from, to[, {bidirectional = true}])`.
template <typename Scripted> int NavGraphBinding<Scripted>::connect(lua_State* L) {
    check(L).connect(readId(L, 2), readId(L, 3), readConnectOptions(L, 4));
    return 0;
}

template <typename Scripted> int NavGraphBinding<Scripted>::disconnect(lua_State* L) {
    check(L).disconnect(readId(L, 2), readId(L, 3), readConnectOptions(L, 4));
    return 0;
}

template <typename Scripted> int NavGraphBinding<Scripted>::isConnected(lua_State* L) {
    lua::Stack::push(L, check(L).isConnected(readId(L, 2), readId(L, 3)));
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::neighbors(lua_State* L) {
    std::vector<std::int64_t> ids;
    check(L).getNeighbors(readId(L, 2), ids);
    pushIds(L, ids);
    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::points(lua_State* L) {
    std::vector<std::int64_t> ids;
    check(L).getPoints(ids);
    pushIds(L, ids);
    return 1;
}

// Returns the id of the point closest to a position with `closestPoint(position[, {includeDisabled}])`, or `nil` for an empty graph.
template <typename Scripted> int NavGraphBinding<Scripted>::closestPoint(lua_State* L) {
    bool includeDisabled = false;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kClosestFields});
        fields.read("includeDisabled", includeDisabled);
    }

    const std::optional<std::int64_t> id = check(L).getClosestPoint(lua::Stack::read<Position>(L, 2), {.includeDisabled = includeDisabled});
    lua::Stack::push(L, id);
    return 1;
}

// Finds a path with `findPath(from, to)` and returns its point ids and cost, or `nil` when there is none.
template <typename Scripted> int NavGraphBinding<Scripted>::findPath(lua_State* L) {
    Scripted& self = lua::Userdata::check<Scripted>(L, 1);
    const std::span<const std::int64_t> path = self.search.findPath(self.graph, readId(L, 2), readId(L, 3));
    if (path.empty()) {
        lua_pushnil(L);
        return 1;
    }

    pushIds(L, path);
    lua::Stack::push(L, self.search.getCost());
    return 2;
}

// Returns a table from point id to the cost of reaching it from the source with `distances(source)`, holding only reachable points.
template <typename Scripted> int NavGraphBinding<Scripted>::distances(lua_State* L) {
    Scripted& self = lua::Userdata::check<Scripted>(L, 1);
    self.search.computeDistances(self.graph, readId(L, 2));
    std::vector<std::int64_t> ids;
    self.graph.getPoints(ids);
    lua_newtable(L);
    for (const std::int64_t id : ids) {
        const float distance = self.search.getDistance(self.graph, id);
        if (std::isfinite(distance)) {
            lua::Stack::push(L, distance);
            lua_rawseti(L, -2, static_cast<lua_Integer>(id));
        }
    }

    return 1;
}

template <typename Scripted> int NavGraphBinding<Scripted>::clear(lua_State* L) {
    check(L).clear();
    return 0;
}

template <typename Scripted> int NavGraphBinding<Scripted>::size(lua_State* L) {
    lua::Stack::push(L, check(L).size());
    return 1;
}

template <typename Scripted> void NavGraphBinding<Scripted>::install(lua_State* L) {
    lua::ClassBuilder<Scripted>(L).function("addPoint", &lua::Binding::native<&addPoint>).function("removePoint", &lua::Binding::native<&removePoint>).function("hasPoint", &lua::Binding::native<&hasPoint>).function("position", &lua::Binding::native<&getPosition>).function("setPosition", &lua::Binding::native<&setPosition>).function("weight", &lua::Binding::native<&getWeight>).function("setWeight", &lua::Binding::native<&setWeight>).function("enabled", &lua::Binding::native<&isEnabled>).function("setEnabled", &lua::Binding::native<&setEnabled>).function("connect", &lua::Binding::native<&connect>).function("disconnect", &lua::Binding::native<&disconnect>).function("connected", &lua::Binding::native<&isConnected>).function("neighbors", &lua::Binding::native<&neighbors>).function("points", &lua::Binding::native<&points>).function("closestPoint", &lua::Binding::native<&closestPoint>).function("findPath", &lua::Binding::native<&findPath>).function("distances", &lua::Binding::native<&distances>).function("clear", &lua::Binding::native<&clear>).property("size", &lua::Binding::native<&size>).install();
}

} // namespace haylen::lua::navigation
