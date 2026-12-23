#include "3d/graphics/SkySight3D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::graphics3d {

SkySight3D SkySight3D::find(const RenderWorld3D& world, const lighting3d::Environment3D::Atmosphere& atmosphere, math::Vec3 eye) {
    const double height = world.getOrigin().y + static_cast<double>(eye.y) - atmosphere.seaLevel;
    return {.world = &world, .height = std::max(height, 0.0), .bodies = SkyBodies3D::find(world)};
}

bool SkySight3D::isNear(const SkySight3D& other, double meters, double share) const noexcept {
    return world == other.world && std::abs(height - other.height) <= std::max(meters, height * share);
}

bool SkySight3D::hasJumpedFrom(const SkySight3D& before) const noexcept {
    return !before.isNear(*this, kJumpMeters, SkyBodies3D::kJumpShare) || bodies.hasJumpedFrom(before.bodies);
}

} // namespace haylen::graphics3d
