#pragma once

#include <memory>
#include <utility>

#include "haylen/3d/physics/World.hpp"

namespace haylen::lua::physics3d {

// A ray cast or a shape cast held by Lua. It keeps its world alive and goes before it, since its world runs it after every step. Its user value is the Lua world object, which hands out the bodies of its hits.
template <typename Cast> struct ScriptedCast {
    template <typename... Args> explicit ScriptedCast(std::shared_ptr<haylen::physics3d::World> keeper, Args&&... args) : world(std::move(keeper)), cast(*world, std::forward<Args>(args)...) {}

    std::shared_ptr<haylen::physics3d::World> world;
    Cast cast;
};

} // namespace haylen::lua::physics3d
