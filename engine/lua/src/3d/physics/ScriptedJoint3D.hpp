#pragma once

#include <memory>

#include "haylen/3d/physics/Joint.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::lua::physics3d {

// A joint held by Lua, which keeps its world alive. Its user value is the Lua world object.
struct ScriptedJoint3D {
    std::shared_ptr<haylen::physics3d::World> world;
    haylen::physics3d::Joint joint;
};

} // namespace haylen::lua::physics3d
