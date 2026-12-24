#pragma once

#include <cstdint>
#include <optional>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/math/RayHit3D.hpp"

namespace haylen::physics3d {

// A hit of a ray cast or a shape cast of a 3D world, in meters: where the cast met the surface of the body, as `math::RayHit3D` describes it with the fraction of the cast and how far it traveled, the body it hit, and the index of the part of a compound that it hit as `shape`, which is nothing for a body of another shape.
struct RaycastHit3D {
    math::RayHit3D hit{};
    Body3D body;
    std::optional<std::uint32_t> shape{};
};

} // namespace haylen::physics3d
