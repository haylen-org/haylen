#pragma once

#include <memory>
#include <utility>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::lua::physics3d {

// A helper that acts on a world in its steps held by Lua, such as a ray cast, a force field or a grabber. It keeps its world alive and goes before it, since its world runs it in every step. The Lua world object keeps the helper object until it is destroyed or the world ends, through `lua::KeptObjects`, and the user value of the helper leads to the Lua world object, which hands out the bodies that the helper reports.
template <typename Helper> struct ScriptedHelper3D {
    template <typename... Args> explicit ScriptedHelper3D(std::shared_ptr<haylen::physics3d::PhysicsWorld3D> keeper, Args&&... args) : world(std::move(keeper)), helper(*world, std::forward<Args>(args)...) {}

    std::shared_ptr<haylen::physics3d::PhysicsWorld3D> world;
    Helper helper;
};

} // namespace haylen::lua::physics3d
