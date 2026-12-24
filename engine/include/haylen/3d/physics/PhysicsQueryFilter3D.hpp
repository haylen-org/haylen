#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/Body3D.hpp"

namespace haylen::physics3d {

// What a query of a 3D world finds: the bodies whose category shares a bit with the mask, sensors only when it asks for them, and never the bodies it ignores, such as the character that casts the ray.
struct PhysicsQueryFilter3D {
    std::uint32_t mask = ~std::uint32_t{0};
    bool sensors = false;
    std::span<const Body3D> ignore{};
};

} // namespace haylen::physics3d
