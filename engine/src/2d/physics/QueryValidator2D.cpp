#include "2d/physics/QueryValidator2D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::physics2d {

void QueryValidator2D::checkPoint(std::string_view what, math::Vec2 point, float scale) {
    const float limit = kMaxMeters * scale;
    const bool inside = std::abs(point.x) <= limit && std::abs(point.y) <= limit;
    if (!inside) {
        throw std::invalid_argument(std::format("The {} of a 2D physics query must be a point of finite numbers within the hundred kilometers around the origin that a 2D world holds.", what));
    }
}

void QueryValidator2D::checkRay(const math::Ray2D& ray, float scale) {
    checkPoint("origin", ray.origin, scale);
    const float length = ray.direction.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > kDirectionTolerance) {
        throw std::invalid_argument("The direction of the ray of a 2D physics query must have a length of one. Make the ray with \"ray2d\" of \"haylen.math\", which scales its direction.");
    }

    if (std::isnan(ray.length) || ray.length < 0.0F) {
        throw std::invalid_argument("The length of the ray of a 2D physics query must be a number of zero or more, or \"math.huge\" for a ray without end.");
    }
}

void QueryValidator2D::checkRadius(float radius, float scale) {
    if (!std::isfinite(radius) || radius < 0.0F || radius > kMaxMeters * scale) {
        throw std::invalid_argument("The radius of a 2D physics query must be a number from 0 to a hundred kilometers.");
    }
}

void QueryValidator2D::checkCircle(const math::Circle2D& circle, float scale) {
    checkPoint("center", circle.center, scale);
    checkRadius(circle.radius, scale);
}

void QueryValidator2D::checkRect(const math::Rect2D& rect, float scale) {
    checkPoint("corner", rect.getMin(), scale);
    checkPoint("corner", rect.getMax(), scale);
    if (!(rect.width >= 0.0F) || !(rect.height >= 0.0F)) {
        throw std::invalid_argument("The rectangle of a 2D physics query must have a width and a height of zero or more. Make it with \"fromMinMax\" of \"haylen.math\" from two corners in any order.");
    }
}

void QueryValidator2D::checkTransform(const World2D::Transform& transform, float scale) {
    checkPoint("position", transform.position, scale);
    if (!std::isfinite(transform.rotation)) {
        throw std::invalid_argument("The rotation of a 2D physics query must be a finite number of radians.");
    }
}

void QueryValidator2D::checkMotion(math::Vec2 motion, float scale) {
    if (!std::isfinite(motion.x) || !std::isfinite(motion.y) || motion.getLength() > kMaxMotionMeters * scale) {
        throw std::invalid_argument("The motion of a shape of a 2D physics query must be a vector of finite numbers no longer than two hundred kilometers.");
    }
}

} // namespace haylen::physics2d
