#include "haylen/math/Geometry3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "haylen/math/Mat3.hpp"

namespace haylen::math {

// Turns the ray into a space where it runs along z and tests on which side of each edge it passes, which gives two triangles that share an edge the same answer for a ray through that edge. Edge tests that land on exactly zero are redone in double precision, where rounding cannot flip their sign.
std::optional<RayHit3D> Geometry3D::raycast(const Ray3D& ray, const Triangle3D& triangle) noexcept {
    const std::array<float, 3> direction{ray.direction.x, ray.direction.y, ray.direction.z};
    std::size_t kz = 0;
    for (std::size_t axis = 1; axis < 3; ++axis) {
        if (std::fabs(direction[axis]) > std::fabs(direction[kz])) {
            kz = axis;
        }
    }

    std::size_t kx = (kz + 1) % 3;
    std::size_t ky = (kx + 1) % 3;
    if (direction[kz] < 0.0F) {
        std::swap(kx, ky);
    }

    const float shearX = direction[kx] / direction[kz];
    const float shearY = direction[ky] / direction[kz];
    const float shearZ = 1.0F / direction[kz];

    const Vec3 relativeA = triangle.a - ray.origin;
    const Vec3 relativeB = triangle.b - ray.origin;
    const Vec3 relativeC = triangle.c - ray.origin;
    const std::array<float, 3> a{relativeA.x, relativeA.y, relativeA.z};
    const std::array<float, 3> b{relativeB.x, relativeB.y, relativeB.z};
    const std::array<float, 3> c{relativeC.x, relativeC.y, relativeC.z};
    const float ax = a[kx] - shearX * a[kz];
    const float ay = a[ky] - shearY * a[kz];
    const float bx = b[kx] - shearX * b[kz];
    const float by = b[ky] - shearY * b[kz];
    const float cx = c[kx] - shearX * c[kz];
    const float cy = c[ky] - shearY * c[kz];

    float u = cx * by - cy * bx;
    float v = ax * cy - ay * cx;
    float w = bx * ay - by * ax;
    if (u == 0.0F || v == 0.0F || w == 0.0F) {
        u = static_cast<float>(static_cast<double>(cx) * static_cast<double>(by) - static_cast<double>(cy) * static_cast<double>(bx));
        v = static_cast<float>(static_cast<double>(ax) * static_cast<double>(cy) - static_cast<double>(ay) * static_cast<double>(cx));
        w = static_cast<float>(static_cast<double>(bx) * static_cast<double>(ay) - static_cast<double>(by) * static_cast<double>(ax));
    }

    if ((u < 0.0F || v < 0.0F || w < 0.0F) && (u > 0.0F || v > 0.0F || w > 0.0F)) {
        return std::nullopt;
    }

    const float determinant = u + v + w;
    if (determinant == 0.0F) {
        return std::nullopt;
    }

    const float scaled = u * shearZ * a[kz] + v * shearZ * b[kz] + w * shearZ * c[kz];
    const float distance = scaled / determinant;
    if (!isWithin(ray, distance)) {
        return std::nullopt;
    }

    // A sliver so thin that its cross product rounds to zero has no side to hit.
    const Vec3 across = Vec3::cross(triangle.b - triangle.a, triangle.c - triangle.a);
    if (across.isZero() || !across.isFinite()) {
        return std::nullopt;
    }

    const Vec3 normal = across.getNormalized();
    return makeHit(ray, distance, Vec3::dot(normal, ray.direction) > 0.0F ? -normal : normal);
}

// Cuts the ray by the pair of planes of each axis and keeps the part inside all three, whose start is the hit.
std::optional<RayHit3D> Geometry3D::raycast(const Ray3D& ray, const Box3D& box) noexcept {
    if (box.contains(ray.origin)) {
        return makeHit(ray, 0.0F, {});
    }

    const std::array<float, 3> origin{ray.origin.x, ray.origin.y, ray.origin.z};
    const std::array<float, 3> direction{ray.direction.x, ray.direction.y, ray.direction.z};
    const std::array<float, 3> low{box.min.x, box.min.y, box.min.z};
    const std::array<float, 3> high{box.max.x, box.max.y, box.max.z};

    float enter = -std::numeric_limits<float>::infinity();
    float leave = std::numeric_limits<float>::infinity();
    std::size_t enterAxis = 0;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (std::fabs(direction[axis]) < kParallel) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis]) {
                return std::nullopt;
            }

            continue;
        }

        const float toLow = (low[axis] - origin[axis]) / direction[axis];
        const float toHigh = (high[axis] - origin[axis]) / direction[axis];
        const float first = std::min(toLow, toHigh);
        const float last = std::max(toLow, toHigh);
        if (first > enter) {
            enter = first;
            enterAxis = axis;
        }

        leave = std::min(leave, last);
    }

    if (enter > leave || !isWithin(ray, enter)) {
        return std::nullopt;
    }

    std::array<float, 3> normal{};
    normal[enterAxis] = direction[enterAxis] > 0.0F ? -1.0F : 1.0F;
    return makeHit(ray, enter, {normal[0], normal[1], normal[2]});
}

// Casts in the space of the box, where it is a box along the axes, and turns the hit back.
std::optional<RayHit3D> Geometry3D::raycast(const Ray3D& ray, const Obb3D& box) noexcept {
    const Quat back{-box.rotation.x, -box.rotation.y, -box.rotation.z, box.rotation.w};
    const Ray3D local{back.rotate(ray.origin - box.center), back.rotate(ray.direction), ray.length};
    const std::optional<RayHit3D> hit = raycast(local, Box3D{-box.halfExtents, box.halfExtents});
    if (!hit) {
        return std::nullopt;
    }

    return makeHit(ray, hit->distance, box.rotation.rotate(hit->normal));
}

// Measures from the point of the ray nearest to the center, whose small numbers keep a far sphere as exact as a near one.
std::optional<RayHit3D> Geometry3D::raycastSphere(const Ray3D& ray, Vec3 center, float radius) noexcept {
    const Vec3 offset = ray.origin - center;
    if (offset.getLengthSquared() <= radius * radius) {
        return makeHit(ray, 0.0F, {});
    }

    const float along = Vec3::dot(offset, ray.direction);
    const Vec3 nearest = offset - ray.direction * along;
    const float discriminant = radius * radius - nearest.getLengthSquared();
    if (!(along <= 0.0F && discriminant >= 0.0F)) {
        return std::nullopt;
    }

    const float inside = std::sqrt(discriminant);
    const float distance = std::max(-along - inside, 0.0F);
    if (!isWithin(ray, distance)) {
        return std::nullopt;
    }

    // A sphere without a radius is a point, which faces the ray that strikes it.
    return makeHit(ray, distance, radius > 0.0F ? (nearest - ray.direction * inside) / radius : -ray.direction);
}

std::optional<RayHit3D> Geometry3D::raycast(const Ray3D& ray, const Sphere3D& sphere) noexcept {
    return raycastSphere(ray, sphere.center, sphere.radius);
}

std::optional<RayHit3D> Geometry3D::raycast(const Ray3D& ray, const Plane3D& plane) noexcept {
    const float facing = Vec3::dot(plane.normal, ray.direction);
    if (std::fabs(facing) < kParallel) {
        return std::nullopt;
    }

    const float distance = -plane.getSignedDistance(ray.origin) / facing;
    if (!isWithin(ray, distance)) {
        return std::nullopt;
    }

    return makeHit(ray, distance, facing < 0.0F ? plane.normal : -plane.normal);
}

// Takes the nearest of the hits on the side of the capsule, a cylinder around its axis, and on the spheres at its ends. The side measures from the point of the ray beside the start of the axis, whose small numbers keep a far capsule as exact as a near one.
std::optional<RayHit3D> Geometry3D::raycast(const Ray3D& ray, const Capsule3D& capsule) noexcept {
    if (capsule.contains(ray.origin)) {
        return makeHit(ray, 0.0F, {});
    }

    std::optional<RayHit3D> nearest = raycastSphere(ray, capsule.start, capsule.radius);
    const std::optional<RayHit3D> endHit = raycastSphere(ray, capsule.end, capsule.radius);
    if (endHit && (!nearest || endHit->distance < nearest->distance)) {
        nearest = endHit;
    }

    const Vec3 axis = capsule.end - capsule.start;
    const Vec3 toOrigin = ray.origin - capsule.start;
    const float beside = -Vec3::dot(toOrigin, ray.direction);
    const Vec3 offset = toOrigin + ray.direction * beside;
    const float axisSquared = axis.getLengthSquared();
    const float axisAlong = Vec3::dot(axis, ray.direction);
    const float quadratic = axisSquared - axisAlong * axisAlong;
    if (quadratic <= kParallel * axisSquared) {
        return nearest;
    }

    const float offsetAlong = Vec3::dot(axis, offset);
    const float linear = axisSquared * Vec3::dot(ray.direction, offset) - offsetAlong * axisAlong;
    const float constant = axisSquared * offset.getLengthSquared() - offsetAlong * offsetAlong - capsule.radius * capsule.radius * axisSquared;
    const float discriminant = linear * linear - quadratic * constant;
    if (discriminant < 0.0F) {
        return nearest;
    }

    const float further = (-linear - std::sqrt(discriminant)) / quadratic;
    const float height = offsetAlong + further * axisAlong;
    const float distance = beside + further;
    if (height <= 0.0F || height >= axisSquared || !isWithin(ray, distance) || (nearest && nearest->distance <= distance)) {
        return nearest;
    }

    const Vec3 outward = offset + ray.direction * further - axis * (height / axisSquared);
    return makeHit(ray, distance, capsule.radius > 0.0F ? outward / capsule.radius : -ray.direction);
}

// The box and the triangle are apart when their shadows on one of thirteen axes do not meet: the three axes of the box, the normal of the triangle and the nine cross products of the axes of the box with the edges of the triangle.
bool Geometry3D::intersects(const Triangle3D& triangle, const Box3D& box) noexcept {
    const Vec3 center = box.min * 0.5F + box.max * 0.5F;
    const Vec3 half = box.max * 0.5F - box.min * 0.5F;
    const std::array<Vec3, 3> corners{triangle.a - center, triangle.b - center, triangle.c - center};
    const std::array<Vec3, 3> edges{corners[1] - corners[0], corners[2] - corners[1], corners[0] - corners[2]};
    const std::array<Vec3, 3> axes{Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}};

    // clang-format off
    const auto separates = [&](Vec3 axis) {
        const float first = Vec3::dot(corners[0], axis);
        const float second = Vec3::dot(corners[1], axis);
        const float third = Vec3::dot(corners[2], axis);
        const float reach = half.x * std::fabs(axis.x) + half.y * std::fabs(axis.y) + half.z * std::fabs(axis.z);
        return std::min({first, second, third}) > reach || std::max({first, second, third}) < -reach;
    };
    // clang-format on

    for (const Vec3 axis : axes) {
        if (separates(axis)) {
            return false;
        }

        for (const Vec3 edge : edges) {
            if (separates(Vec3::cross(axis, edge))) {
                return false;
            }
        }
    }

    return !separates(Vec3::cross(edges[0], edges[1]));
}

// Projects both boxes on the three axes of each box and the nine cross products of their axes. A tiny amount added to the products of parallel axes keeps their cross products, which are near zero, from separating boxes by rounding.
bool Geometry3D::intersects(const Obb3D& lhs, const Obb3D& rhs) noexcept {
    const Mat3 lhsAxes = lhs.getAxes();
    const Mat3 rhsAxes = rhs.getAxes();
    const std::array<float, 3> lhsExtents{lhs.halfExtents.x, lhs.halfExtents.y, lhs.halfExtents.z};
    const std::array<float, 3> rhsExtents{rhs.halfExtents.x, rhs.halfExtents.y, rhs.halfExtents.z};

    std::array<std::array<float, 3>, 3> turn{};
    std::array<std::array<float, 3>, 3> absolute{};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            turn[row][column] = Vec3::dot(lhsAxes.getColumn(row), rhsAxes.getColumn(column));
            absolute[row][column] = std::fabs(turn[row][column]) + 1e-6F;
        }
    }

    const Vec3 between = rhs.center - lhs.center;
    const std::array<float, 3> t{Vec3::dot(between, lhsAxes.getColumn(0)), Vec3::dot(between, lhsAxes.getColumn(1)), Vec3::dot(between, lhsAxes.getColumn(2))};

    for (std::size_t i = 0; i < 3; ++i) {
        const float reach = lhsExtents[i] + rhsExtents[0] * absolute[i][0] + rhsExtents[1] * absolute[i][1] + rhsExtents[2] * absolute[i][2];
        if (std::fabs(t[i]) > reach) {
            return false;
        }
    }

    for (std::size_t j = 0; j < 3; ++j) {
        const float reach = lhsExtents[0] * absolute[0][j] + lhsExtents[1] * absolute[1][j] + lhsExtents[2] * absolute[2][j] + rhsExtents[j];
        const float distance = t[0] * turn[0][j] + t[1] * turn[1][j] + t[2] * turn[2][j];
        if (std::fabs(distance) > reach) {
            return false;
        }
    }

    for (std::size_t i = 0; i < 3; ++i) {
        const std::size_t i1 = (i + 1) % 3;
        const std::size_t i2 = (i + 2) % 3;
        for (std::size_t j = 0; j < 3; ++j) {
            const std::size_t j1 = (j + 1) % 3;
            const std::size_t j2 = (j + 2) % 3;
            const float lhsReach = lhsExtents[i1] * absolute[i2][j] + lhsExtents[i2] * absolute[i1][j];
            const float rhsReach = rhsExtents[j1] * absolute[i][j2] + rhsExtents[j2] * absolute[i][j1];
            const float distance = t[i2] * turn[i1][j] - t[i1] * turn[i2][j];
            if (std::fabs(distance) > lhsReach + rhsReach) {
                return false;
            }
        }
    }

    return true;
}

// Minimizes the distance between a point of each segment, clamping the parameter of each to the segment, and handles segments of zero length as points.
std::pair<Vec3, Vec3> Geometry3D::closestPoints(const Segment3D& lhs, const Segment3D& rhs) noexcept {
    const Vec3 first = lhs.end - lhs.start;
    const Vec3 second = rhs.end - rhs.start;
    const Vec3 offset = lhs.start - rhs.start;
    const float firstSquared = first.getLengthSquared();
    const float secondSquared = second.getLengthSquared();
    const float secondOffset = Vec3::dot(second, offset);

    if (firstSquared == 0.0F && secondSquared == 0.0F) {
        return {lhs.start, rhs.start};
    }

    if (firstSquared == 0.0F) {
        return {lhs.start, rhs.getClosestPoint(lhs.start)};
    }

    const float firstOffset = Vec3::dot(first, offset);
    if (secondSquared == 0.0F) {
        return {lhs.getClosestPoint(rhs.start), rhs.start};
    }

    const float across = Vec3::dot(first, second);
    const float denominator = firstSquared * secondSquared - across * across;
    float s = denominator > 0.0F ? std::clamp((across * secondOffset - firstOffset * secondSquared) / denominator, 0.0F, 1.0F) : 0.0F;
    float t = (across * s + secondOffset) / secondSquared;
    if (t < 0.0F) {
        t = 0.0F;
        s = std::clamp(-firstOffset / firstSquared, 0.0F, 1.0F);
    } else if (t > 1.0F) {
        t = 1.0F;
        s = std::clamp((across - firstOffset) / firstSquared, 0.0F, 1.0F);
    }

    return {lhs.start + first * s, rhs.start + second * t};
}

} // namespace haylen::math
