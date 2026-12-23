#pragma once

#include "haylen/2d/navigation/Graph2D.hpp"
#include "haylen/2d/navigation/GraphSearch2D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::navigation2d {

// A graph of waypoints of 2D created from Lua, with the search that serves its paths so they reuse its buffers.
struct ScriptedGraph2D {
    haylen::navigation2d::Graph2D graph;
    haylen::navigation2d::GraphSearch2D search;
};

} // namespace haylen::lua::navigation2d

namespace haylen::lua {

template <> struct Type<lua::navigation2d::ScriptedGraph2D> {
    static constexpr const char* kName = "haylen.NavGraph2D";
    using Storage = lua::navigation2d::ScriptedGraph2D;
};

} // namespace haylen::lua
