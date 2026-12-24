#pragma once

#include <memory>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"

namespace haylen::lua::navigation2d {

// A crowd of Lua with the mesh it walks, which it keeps alive, or without one for a crowd that a plugin handed out, which keeps what it needs of its mesh. The navigation plugin follows the crowd for its debug drawing while the crowd lives.
struct ScriptedCrowd2D {
    std::shared_ptr<haylen::navigation2d::NavMesh2D> mesh;
    std::shared_ptr<haylen::navigation2d::Crowd2D> crowd;
};

} // namespace haylen::lua::navigation2d
