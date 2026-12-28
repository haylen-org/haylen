#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics2d {

// A helper that acts on a 2D physics world in its steps or moves through it, such as a vehicle, a force field, a fluid or a character, and keeps a state of its own besides the bodies and joints of the world. The world joins that state to its saved state, its layout and its state hash, so a restore brings the helper back with the bodies and the steps after it run as they ran after the save. A helper adds itself with `PhysicsWorld2D::addHelper` and removes itself before it ends, and a world keeps its helpers in the order they were added, so two worlds that take each other's states add the same helpers in the same order. A plugin that acts on a world the same way implements it too.
class WorldHelper2D {
  public:
    WorldHelper2D() = default;
    virtual ~WorldHelper2D() = default;

    WorldHelper2D(const WorldHelper2D&) = delete;
    WorldHelper2D& operator=(const WorldHelper2D&) = delete;

    // Appends the state of the helper to the bytes through `physics::StateBytes`.
    virtual void saveState(std::vector<std::byte>& bytes) const = 0;

    // Takes back the state that `saveState` appended from the front of the bytes and moves past it, or returns false for bytes that end first.
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte>& bytes) = 0;

    // Mixes what a state needs to match before it restores, such as the kind of the helper, into the layout of the world.
    virtual void hashLayout(core::Fnv1a<std::uint64_t>& hash) const = 0;

    // Mixes everything that the helper keeps and saves besides the bodies and joints of the world, such as its input, its targets and the settings that change while it runs, bit for bit into the state hash of the world, so the worlds of two players hash apart in the step that told their helpers different things.
    virtual void hashState(core::Fnv1a<std::uint64_t>& hash) const = 0;
};

} // namespace haylen::physics2d
