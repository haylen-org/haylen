#pragma once

#include <memory>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The solid of a distance field that the particles of `collision.type` `field` hit, with where the origin of the space of the field stands in the world. The particles follow every edit of the field and collide with nothing past its samples.
struct PlacedDistanceField3D {
    std::shared_ptr<const procedural3d::DistanceField3D> field{};
    math::Vec3 position{};
};

} // namespace haylen::particles3d
