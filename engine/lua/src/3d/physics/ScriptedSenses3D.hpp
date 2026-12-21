#pragma once

#include <memory>
#include <utility>

#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::lua::physics3d {

// The senses of a world held by Lua, which keep their world alive. The world object keeps them in its state, and every sight and hearing keeps them alive, so the senses go after their last sense.
struct ScriptedSenses3D {
    explicit ScriptedSenses3D(std::shared_ptr<haylen::physics3d::World> keeper) : world(std::move(keeper)), senses(*world) {}

    std::shared_ptr<haylen::physics3d::World> world;
    haylen::physics3d::Senses3D senses;
};

} // namespace haylen::lua::physics3d
