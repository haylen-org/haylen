#include "3d/graphics/SkySight3D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::graphics3d {

SkySight3D SkySight3D::find(const RenderWorld3D& world, const lighting3d::Environment3D::Options& options, math::Vec3 eye, const math::Quat& worldRotation) {
    const math::DVec3 place = world.getOrigin() + math::DVec3::fromVec3(eye);
    SkySight3D sight{.world = &world, .height = std::max(place.y - options.atmosphere.seaLevel, 0.0), .bodies = SkyBodies3D::find(world), .time = world.getTime(), .place = place};
    if (options.sky == lighting3d::Environment3D::Sky::Atmosphere && options.atmosphere.moonPhases) {
        sight.bodies.lightMoon();
    }

    if (options.sky == lighting3d::Environment3D::Sky::Shader) {
        sight.turn = worldRotation;
        sight.bodies.turn((worldRotation * options.rotation).getNormalized().getInverse());
    }

    return sight;
}

bool SkySight3D::isNear(const SkySight3D& other, double meters, double share) const noexcept {
    return world == other.world && std::abs(height - other.height) <= std::max(meters, height * share);
}

bool SkySight3D::hasJumpedFrom(const SkySight3D& before) const noexcept {
    return !before.isNear(*this, kJumpMeters, SkyBodies3D::kJumpShare) || bodies.hasJumpedFrom(before.bodies);
}

} // namespace haylen::graphics3d
