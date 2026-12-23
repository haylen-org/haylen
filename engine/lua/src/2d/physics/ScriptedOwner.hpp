#pragma once

#include <memory>
#include <optional>
#include <utility>

#include "haylen/2d/physics/World2D.hpp"

namespace haylen::lua::physics2d {

// A helper of a world held by Lua, such as a vehicle, a terrain, a fluid or a tile collision. One whose class has no `destroy` ends as its C++ object goes. It keeps its world alive and goes before it, because it destroys the bodies it owns in that world. The Lua world object keeps it through `lua::KeptObjects` until its end, and its user value is that object, which reaches its bodies.
template <typename Owner> struct ScriptedOwner {
    template <typename... Args> explicit ScriptedOwner(std::shared_ptr<haylen::physics2d::World2D> keeper, Args&&... args) : world(std::move(keeper)) {
        object.emplace(*world, std::forward<Args>(args)...);
    }

    [[nodiscard]] bool isValid() const {
        if (!object || world->isDestroyed()) {
            return false;
        }

        if constexpr (requires { object->isValid(); }) {
            return object->isValid();
        } else {
            return true;
        }
    }

    std::shared_ptr<haylen::physics2d::World2D> world;
    std::optional<Owner> object;
};

} // namespace haylen::lua::physics2d
