#pragma once

#include <array>

#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// What the sky of an atmosphere depends on besides its air: the world that the sky belongs to, which only tells one sky from another, with its time in seconds, the height of the eye over the sea level in meters, the sun and the moon of the world, and the place of the eye in the world as it was before its origin moved. The `CloudLayers3D` adds where the eye stands in each layer of clouds: how far it is from a point that drifts with the clouds along x and z, and how far over it the layer lies along y. The bodies of the sky of a shader lie in the space of that sky, and the turn is the rotation that the world gives it, which tells apart two skies of one shader that see them elsewhere. The sight of a capture whose sky moves with the time tells that it stays at its moment, so its light bakes apart from that of the views, whose sky moves on.
struct SkySight3D {
    const RenderWorld3D* world = nullptr;
    double height = 0.0;
    SkyBodies3D bodies{};
    double time = 0.0;
    math::DVec3 place{};
    std::array<math::DVec3, lighting3d::Environment3D::kMaxCloudLayers> clouds{};
    math::Quat turn = math::Quat::identity();
    bool captured = false;

    // The sight of an eye at a position of a world under an environment, whose moon shows its phase where the atmosphere asks for it. The sea level lies in the world before its origin moved, so it follows a moved origin. An eye under the sea level sees the sky of the sea level. The rotation of the world turns the sky of its own environment.
    [[nodiscard]] static SkySight3D find(const RenderWorld3D& world, const lighting3d::Environment3D::Options& options, math::Vec3 eye, const math::Quat& worldRotation = math::Quat::identity());

    // Whether another eye of the same world sees the same sky, at a height within the meters and the share of this one.
    [[nodiscard]] bool isNear(const SkySight3D& other, double meters, double share) const noexcept;

    // Whether the sky changed at once since the sight of a moment before, as at a cut: another world, a body that jumped or an eye that rose or sank by more than `kJumpMeters` and a tenth of its height.
    [[nodiscard]] bool hasJumpedFrom(const SkySight3D& before) const noexcept;

    static constexpr double kJumpMeters = 500.0;
};

} // namespace haylen::graphics3d
