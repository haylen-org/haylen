#include "3d/physics/QueryValidator3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::physics3d {

void QueryValidator3D::checkPoint(std::string_view what, math::Vec3 point) {
    const bool inside = std::abs(point.x) <= kMaxCoordinate && std::abs(point.y) <= kMaxCoordinate && std::abs(point.z) <= kMaxCoordinate;
    if (!inside) {
        throw std::invalid_argument(std::format("The {} of a 3D physics query must be a point of finite numbers within a thousand kilometers of the origin.", what));
    }
}

void QueryValidator3D::checkRay(const math::Ray3D& ray) {
    checkPoint("origin", ray.origin);
    const float length = ray.direction.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > kDirectionTolerance) {
        throw std::invalid_argument("The direction of the ray of a 3D physics query must have a length of one. Make the ray with \"ray3d\" of \"haylen.math\", which scales its direction.");
    }

    if (std::isnan(ray.length) || ray.length < 0.0F) {
        throw std::invalid_argument("The length of the ray of a 3D physics query must be a number of zero or more, or \"math.huge\" for a ray without end.");
    }
}

void QueryValidator3D::checkSphere(const math::Sphere3D& sphere) {
    checkPoint("center", sphere.center);
    if (!std::isfinite(sphere.radius) || sphere.radius < 0.0F || sphere.radius > kMaxCoordinate) {
        throw std::invalid_argument("The radius of the sphere of a 3D physics query must be a number from 0 to a thousand kilometers.");
    }
}

void QueryValidator3D::checkBox(const math::Box3D& box) {
    checkPoint("smallest corner", box.min);
    checkPoint("largest corner", box.max);
    if (box.isEmpty()) {
        throw std::invalid_argument("The box of a 3D physics query must have its smallest corner at or below its largest corner on every axis.");
    }
}

void QueryValidator3D::checkShape(const CollisionShape3D& shape, std::string_view backend) {
    if (shape.getBackendName() != backend) {
        throw std::invalid_argument(std::format("The shape of a 3D physics query was made by the 3D physics backend \"{}\", and the world takes only shapes of its own backend \"{}\".", shape.getBackendName(), backend));
    }

    if (!shape.isSolid()) {
        throw std::invalid_argument(std::format("A 3D physics query takes a shape with a volume, and a {} has none. Give the query a convex shape or a compound of convex shapes.", core::EnumNames<CollisionShape3D::Kind>::name(shape.getKind())));
    }
}

void QueryValidator3D::checkTransform(const Body3D::Transform& transform) {
    checkPoint("position", transform.position);
    const float length = transform.rotation.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > kDirectionTolerance) {
        throw std::invalid_argument("The rotation of a 3D physics query must be a quaternion of length one.");
    }
}

void QueryValidator3D::checkMotion(math::Vec3 motion) {
    if (!motion.isFinite() || motion.getLength() > kMaxMotion) {
        throw std::invalid_argument("The motion of a shape of a 3D physics query must be a vector of finite numbers no longer than two thousand kilometers.");
    }
}

} // namespace haylen::physics3d
