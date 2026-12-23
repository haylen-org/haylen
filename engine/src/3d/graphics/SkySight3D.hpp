#pragma once

#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// What the sky of an atmosphere depends on besides its air: the world that the sky belongs to, which only tells one sky from another, the height of the eye over the sea level in meters, and the sun and the moon of the world.
struct SkySight3D {
    const RenderWorld3D* world = nullptr;
    double height = 0.0;
    SkyBodies3D bodies{};

    // The sight of an eye at a position of a world under an environment, whose moon shows its phase where the atmosphere asks for it. The sea level lies in the world before its origin moved, so it follows a moved origin. An eye under the sea level sees the sky of the sea level.
    [[nodiscard]] static SkySight3D find(const RenderWorld3D& world, const lighting3d::Environment3D::Options& options, math::Vec3 eye);

    // Whether another eye of the same world sees the same sky, at a height within the meters and the share of this one.
    [[nodiscard]] bool isNear(const SkySight3D& other, double meters, double share) const noexcept;

    // Whether the sky changed at once since the sight of a moment before, as at a cut: another world, a body that jumped or an eye that rose or sank by more than `kJumpMeters` and a tenth of its height.
    [[nodiscard]] bool hasJumpedFrom(const SkySight3D& before) const noexcept;

    static constexpr double kJumpMeters = 500.0;
};

} // namespace haylen::graphics3d
