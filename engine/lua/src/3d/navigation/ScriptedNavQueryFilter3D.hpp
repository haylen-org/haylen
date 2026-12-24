#pragma once

#include <string>
#include <vector>

#include "haylen/3d/navigation/NavQueryFilter3D.hpp"

namespace haylen::lua::navigation3d {

// A filter of Lua with the names of the areas of the mesh or the volume it was made for, so the costs it reports go by name.
struct ScriptedNavQueryFilter3D {
    haylen::navigation3d::NavQueryFilter3D filter;
    std::vector<std::string> areas;
};

} // namespace haylen::lua::navigation3d
