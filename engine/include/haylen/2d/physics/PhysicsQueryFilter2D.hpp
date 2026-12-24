#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "haylen/2d/physics/Body2D.hpp"

namespace haylen::physics2d {

struct RaycastHit2D;

// What a query of a 2D world finds: the parts whose category shares a bit with the mask, sensors only when it asks for them, and never the bodies it ignores, such as the character that casts the ray. A cast then hands each hit that passes, in order from its start, to `accept` when it is set, which takes the hit or skips it and keeps looking, such as a shot that passes through glass. The function runs after the cast left the simulation, so it may run any code, even code that changes the world, and only the casts of the frame thread take it.
struct PhysicsQueryFilter2D {
    std::uint32_t mask = ~std::uint32_t{0};
    bool sensors = false;
    std::span<const Body2D> ignore{};
    std::function<bool(const RaycastHit2D&)> accept{};
};

} // namespace haylen::physics2d
