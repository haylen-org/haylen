#pragma once

#include <memory>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"

namespace haylen::lua::navigation2d {

// A crowd of Lua with the mesh it walks, which it keeps alive, and the filters its agents named, in the order of the filters of the crowd. The navigation plugin follows the crowd for its debug drawing while the crowd lives.
struct ScriptedCrowd2D {
    std::shared_ptr<haylen::navigation2d::NavMesh2D> mesh;
    std::shared_ptr<haylen::navigation2d::Crowd2D> crowd;
    std::vector<haylen::navigation2d::NavQueryFilter2D> filters;
};

} // namespace haylen::lua::navigation2d
