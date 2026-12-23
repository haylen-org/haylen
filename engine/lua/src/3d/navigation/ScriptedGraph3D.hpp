#pragma once

#include "haylen/3d/navigation/Graph3D.hpp"
#include "haylen/3d/navigation/GraphSearch3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::navigation3d {

// A graph of waypoints of 3D created from Lua, with the search that serves its paths so they reuse its buffers.
struct ScriptedGraph3D {
    haylen::navigation3d::Graph3D graph;
    haylen::navigation3d::GraphSearch3D search;
};

} // namespace haylen::lua::navigation3d

namespace haylen::lua {

template <> struct Type<lua::navigation3d::ScriptedGraph3D> {
    static constexpr const char* kName = "haylen.NavGraph3D";
    using Storage = lua::navigation3d::ScriptedGraph3D;
};

} // namespace haylen::lua
