#pragma once

#include <string>
#include <vector>

#include "haylen/3d/navigation/QueryFilter.hpp"

namespace haylen::lua::navigation3d {

// A filter of Lua with the names of the areas of the mesh or the volume it was made for, so the costs it reports go by name.
struct ScriptedQueryFilter3D {
    haylen::navigation3d::QueryFilter filter;
    std::vector<std::string> areas;
};

} // namespace haylen::lua::navigation3d
