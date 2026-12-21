#pragma once

#include <memory>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"

namespace haylen::lua::navigation3d {

// A crowd of Lua with the mesh it walks, which it keeps alive, and the filters its agents named, in the order of the filters of the crowd. The navigation plugin follows the crowd for its debug drawing while the crowd lives.
struct ScriptedCrowd3D {
    std::shared_ptr<haylen::navigation3d::NavMesh3D> mesh;
    std::shared_ptr<haylen::navigation3d::Crowd3D> crowd;
    std::vector<haylen::navigation3d::NavQueryFilter3D> filters;
};

} // namespace haylen::lua::navigation3d
