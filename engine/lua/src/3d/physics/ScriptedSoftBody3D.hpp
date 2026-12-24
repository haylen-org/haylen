#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::lua::physics3d {

// A soft body held by Lua, which keeps its world alive, with the storage that its moves and skins reuse. Its user value is the Lua world object.
struct ScriptedSoftBody3D {
    std::shared_ptr<haylen::physics3d::PhysicsWorld3D> world;
    haylen::physics3d::SoftBody3D softBody;
    std::vector<std::uint32_t> vertices{};
    std::vector<float> targets{};
    std::vector<haylen::math::Mat4> matrices{};
};

} // namespace haylen::lua::physics3d
