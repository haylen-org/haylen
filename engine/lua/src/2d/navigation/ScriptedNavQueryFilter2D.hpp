#pragma once

#include <string>
#include <vector>

#include "haylen/2d/navigation/NavQueryFilter2D.hpp"

namespace haylen::lua::navigation2d {

// A filter of Lua with the names of the areas of the mesh it was made for, so the costs it reports go by name.
struct ScriptedNavQueryFilter2D {
    haylen::navigation2d::NavQueryFilter2D filter;
    std::vector<std::string> areas;
};

} // namespace haylen::lua::navigation2d
