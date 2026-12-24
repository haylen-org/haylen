#pragma once

#include <memory>
#include <utility>

namespace haylen::lua::physics {

// A helper of a physics world of either dimension that Lua holds and shares with whoever else holds it, such as a vehicle that a plugin added or the component of a node built. It keeps its world alive and lets go of the helper before it. The user value of its object is the Lua world object, which hands out the bodies of the helper, and keeps the object of a helper that a script made until it is destroyed or the world ends, through `lua::KeptObjects`. A helper whose class has no `destroy` ends as its last holder lets go of it.
template <typename World, typename Helper> struct SharedHelper {
    SharedHelper(std::shared_ptr<World> keeper, std::shared_ptr<Helper> held) noexcept : world(std::move(keeper)), helper(std::move(held)) {}

    [[nodiscard]] bool isValid() const {
        if (!helper || world->isDestroyed()) {
            return false;
        }

        if constexpr (requires { helper->isValid(); }) {
            return helper->isValid();
        } else {
            return true;
        }
    }

    // Two objects are equal when they hold the same helper.
    friend bool operator==(const SharedHelper& left, const SharedHelper& right) noexcept {
        return left.helper == right.helper;
    }

    std::shared_ptr<World> world;
    std::shared_ptr<Helper> helper;
};

} // namespace haylen::lua::physics
