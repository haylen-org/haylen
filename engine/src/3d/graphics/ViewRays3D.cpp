#include "3d/graphics/ViewRays3D.hpp"

#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

ViewRays3D ViewRays3D::make(const math::Mat4& viewMatrix, const math::Mat4& projection, int width, int height, float start) noexcept {
    const std::array<float, 16>& rows = projection.values;
    const math::Mat4 toWorld = viewMatrix.getAffineInverse();
    const float across = 2.0F / (static_cast<float>(width) * rows[0]);
    const float down = -2.0F / (static_cast<float>(height) * rows[5]);
    const bool perspective = rows[11] != 0.0F;
    const math::Vec3 corner = perspective ? math::Vec3{(rows[8] - 1.0F) / rows[0], (rows[9] + 1.0F) / rows[5], -1.0F} : math::Vec3{(-1.0F - rows[12]) / rows[0], (1.0F - rows[13]) / rows[5], 0.0F};
    const math::Vec3 first = toWorld.applyVector(corner);
    const math::Vec3 right = toWorld.applyVector({across, 0.0F, 0.0F});
    const math::Vec3 below = toWorld.applyVector({0.0F, down, 0.0F});
    const math::Vec3 forward = toWorld.applyVector({0.0F, 0.0F, -1.0F});
    const math::Vec3 eye = toWorld.apply(math::Vec3{});

    const float reach = perspective ? start : 1.0F;
    const math::Vec3 origin = eye + first * reach + (perspective ? math::Vec3{} : forward * start);
    const math::Vec3 direction = perspective ? first : forward;
    const float turns = perspective ? 1.0F : 0.0F;
    // clang-format off
    const auto pack = [](math::Vec3 value) { return std::array<float, 4>{value.x, value.y, value.z, 0.0F}; };
    // clang-format on
    return {
        .origin = pack(origin),
        .originAcross = pack(right * reach),
        .originDown = pack(below * reach),
        .direction = pack(direction),
        .directionAcross = pack(right * turns),
        .directionDown = pack(below * turns),
    };
}

} // namespace haylen::graphics3d
