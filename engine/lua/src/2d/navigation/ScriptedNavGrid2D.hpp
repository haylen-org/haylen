#pragma once

#include "haylen/2d/navigation/GridSearch2D.hpp"
#include "haylen/2d/navigation/NavGrid2D.hpp"

namespace haylen::lua::navigation2d {

// A navigation grid created from Lua, with the search that serves its paths so they reuse its buffers.
struct ScriptedNavGrid2D {
    haylen::navigation2d::NavGrid2D grid;
    haylen::navigation2d::GridSearch2D search;
};

} // namespace haylen::lua::navigation2d
