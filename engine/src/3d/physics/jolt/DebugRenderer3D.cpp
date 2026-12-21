#include "3d/physics/jolt/DebugRenderer3D.hpp"

#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d::jolt {

DebugRenderer3D& DebugRenderer3D::get() {
    static DebugRenderer3D& renderer = *new DebugRenderer3D();
    return renderer;
}

void DebugRenderer3D::DrawLine(JPH::RVec3Arg from, JPH::RVec3Arg to, JPH::ColorArg color) noexcept {
    if (drawing == nullptr) {
        return;
    }

    drawing->drawLine({from.GetX(), from.GetY(), from.GetZ()}, {to.GetX(), to.GetY(), to.GetZ()}, kThickness, toColor(color));
}

void DebugRenderer3D::DrawText3D(JPH::RVec3Arg position, const std::string_view& text, JPH::ColorArg color, float) noexcept {
    if (drawing == nullptr) {
        return;
    }

    drawing->drawText({position.GetX(), position.GetY(), position.GetZ()}, text, kLabelSize, toColor(color));
}

math::Color DebugRenderer3D::toColor(JPH::ColorArg color) noexcept {
    return math::Color::fromRgba8(color.r, color.g, color.b, color.a);
}

} // namespace haylen::physics3d::jolt
