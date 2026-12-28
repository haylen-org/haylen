#pragma once

#include <cstdint>

#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics3d {

// A helper that acts on a 3D physics world in its steps or moves through it, such as a vehicle, a force field, a ragdoll or a character, and keeps a state of its own besides the bodies and joints of the world. The world joins that state to its saved state, its layout and its state hash, so a restore brings the helper back with the bodies and the steps after it run as they ran after the save. A helper adds itself with `PhysicsWorld3D::addHelper` and removes itself before it ends, and a world keeps its helpers in the order they were added, so two worlds that take each other's states add the same helpers in the same order. A plugin that acts on a world the same way implements it too.
class WorldHelper3D {
  public:
    WorldHelper3D() = default;
    virtual ~WorldHelper3D() = default;

    WorldHelper3D(const WorldHelper3D&) = delete;
    WorldHelper3D& operator=(const WorldHelper3D&) = delete;

    // Appends the state of the helper.
    virtual void saveState(WorldState3D::Writer& state) const = 0;

    // Takes back what `saveState` appended, or returns false for a state that ends first. The bodies and joints of the world take their own state after the helpers, so a helper that changes them here, such as a character that takes back its shape, leaves them to that state.
    [[nodiscard]] virtual bool restoreState(WorldState3D::Reader& state) = 0;

    // Mixes what a state needs to match before it restores, such as the kind of the helper, into the layout of the world.
    virtual void hashLayout(core::Fnv1a<std::uint64_t>& hash) const = 0;

    // Mixes everything that the helper keeps and saves besides the bodies and joints of the world, such as its input, its targets and the settings that change while it runs, bit for bit into the state hash of the world, so the worlds of two players hash apart in the step that told their helpers different things.
    virtual void hashState(core::Fnv1a<std::uint64_t>& hash) const = 0;
};

} // namespace haylen::physics3d
