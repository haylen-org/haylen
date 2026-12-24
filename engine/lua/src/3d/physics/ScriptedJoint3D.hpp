#pragma once

#include <memory>

#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::lua::physics3d {

// A joint held by Lua, which keeps its world alive. Its user value is the Lua world object.
struct ScriptedJoint3D {
    std::shared_ptr<haylen::physics3d::PhysicsWorld3D> world;
    haylen::physics3d::Joint3D joint;
};

} // namespace haylen::lua::physics3d
