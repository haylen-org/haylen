#pragma once

#include <vector>

#include "haylen/2d/spatial/OverlapWorld2D.hpp"

namespace haylen::lua::spatial2d {

// An overlap world in Lua with the buffer of contacts it fills, so a step reuses its memory.
struct ScriptedOverlapWorld2D {
    haylen::spatial2d::OverlapWorld2D world;
    std::vector<haylen::spatial2d::OverlapWorld2D::Contact> contacts{};
};

} // namespace haylen::lua::spatial2d
