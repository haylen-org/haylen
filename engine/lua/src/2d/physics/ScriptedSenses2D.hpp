#pragma once

#include <memory>
#include <utility>

#include "haylen/2d/physics/Senses2D.hpp"
#include "haylen/2d/physics/World2D.hpp"

namespace haylen::lua::physics2d {

// The senses of a world held by Lua, which keep their world alive. The world object keeps them in its state, and every sight and hearing keeps them alive, so the senses go after their last sense.
struct ScriptedSenses2D {
    explicit ScriptedSenses2D(std::shared_ptr<haylen::physics2d::World2D> keeper) : world(std::move(keeper)), senses(*world) {}

    std::shared_ptr<haylen::physics2d::World2D> world;
    haylen::physics2d::Senses2D senses;
};

} // namespace haylen::lua::physics2d
