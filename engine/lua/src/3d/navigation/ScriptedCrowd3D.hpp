#pragma once

#include <memory>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"

namespace haylen::lua::navigation3d {

// A crowd of Lua with the mesh it walks, which it keeps alive, or without one for a crowd that a plugin handed out, which keeps what it needs of its mesh. The navigation plugin follows the crowd for its debug drawing while the crowd lives.
struct ScriptedCrowd3D {
    std::shared_ptr<haylen::navigation3d::NavMesh3D> mesh;
    std::shared_ptr<haylen::navigation3d::Crowd3D> crowd;
};

} // namespace haylen::lua::navigation3d
