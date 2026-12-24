#include "haylen/math/Transform3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::math {

Transform3D Transform3D::fromMatrix(const Mat4& matrix) {
    const Mat4::Decomposition parts = matrix.decompose();
    return {parts.translation, parts.rotation, parts.scale};
}

// Turning after a mirror along some axes equals mirroring after the turn that this returns, whose axis is mirrored and whose angle runs the other way for an odd count of mirrored axes.
Quat Transform3D::mirror(Quat turn) const noexcept {
    const Vec3 signs{std::copysign(1.0F, scale.x), std::copysign(1.0F, scale.y), std::copysign(1.0F, scale.z)};
    return {turn.x * signs.y * signs.z, turn.y * signs.x * signs.z, turn.z * signs.x * signs.y, turn.w};
}

Transform3D Transform3D::operator*(const Transform3D& child) const noexcept {
    return {apply(child.position), rotation * mirror(child.rotation), scale * child.scale};
}

void Transform3D::checkScale() const {
    if (scale.x == 0.0F || scale.y == 0.0F || scale.z == 0.0F || !scale.isFinite()) {
        throw std::invalid_argument("The transform scales an axis to zero or to infinity, so nothing undoes it.");
    }
}

Vec3 Transform3D::applyNormal(Vec3 normal) const {
    checkScale();
    return rotation.rotate(normal / scale).getNormalized();
}

Vec3 Transform3D::applyInverse(Vec3 point) const {
    return applyInverseVector(point - position);
}

Vec3 Transform3D::applyInverseVector(Vec3 vector) const {
    checkScale();
    const Quat back{-rotation.x, -rotation.y, -rotation.z, rotation.w};
    return back.rotate(vector) / scale;
}

Quat Transform3D::applyInverseRotation(Quat turn) const {
    return mirror(rotation.getInverse() * turn);
}

// The half turn runs around the axis that keeps its sign: x while both y and z mirror, z while only y does and y while only z does, and the sign that is left of the three goes to x.
Transform3D Transform3D::foldMirrors() const noexcept {
    const bool mirrorsY = std::signbit(scale.y);
    const bool mirrorsZ = std::signbit(scale.z);
    if (!mirrorsY && !mirrorsZ) {
        return *this;
    }

    const Quat halfTurn{mirrorsY && mirrorsZ ? 1.0F : 0.0F, mirrorsY ? 0.0F : 1.0F, mirrorsZ ? 0.0F : 1.0F, 0.0F};
    return {position, rotation * halfTurn, {mirrorsY == mirrorsZ ? scale.x : -scale.x, std::fabs(scale.y), std::fabs(scale.z)}};
}

Transform3D Transform3D::getInverse() const {
    checkScale();
    const Vec3 size{std::fabs(scale.x), std::fabs(scale.y), std::fabs(scale.z)};
    if (std::max({size.x, size.y, size.z}) - std::min({size.x, size.y, size.z}) > kScaleRounding * std::max({size.x, size.y, size.z})) {
        throw std::invalid_argument("A transform whose scale differs between axes has no inverse of the same form. Invert its matrix instead.");
    }

    const Quat back{-rotation.x, -rotation.y, -rotation.z, rotation.w};
    const Vec3 inverseScale = Vec3{1.0F, 1.0F, 1.0F} / scale;
    return {back.rotate(-position) * inverseScale, mirror(back), inverseScale};
}

Transform3D Transform3D::lerp(const Transform3D& from, const Transform3D& to, float t) noexcept {
    return {Vec3::lerp(from.position, to.position, t), Quat::slerp(from.rotation, to.rotation, t), Vec3::lerp(from.scale, to.scale, t)};
}

bool Transform3D::approximately(const Transform3D& lhs, const Transform3D& rhs, float epsilon) noexcept {
    return Vec3::approximately(lhs.position, rhs.position, epsilon) && Quat::approximately(lhs.rotation, rhs.rotation, epsilon) && Vec3::approximately(lhs.scale, rhs.scale, epsilon);
}

} // namespace haylen::math
