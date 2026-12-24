#include "haylen/graphics/GizmoPointHandle.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics {

void GizmoPointHandle::Options::check() const {
    if (name.empty()) {
        throw std::invalid_argument("A point handle of a gizmo needs a name.");
    }
    if (!point.isFinite() || (anchor && !anchor->isFinite()) || !direction.isFinite()) {
        throw std::invalid_argument("The point, the anchor and the direction of a point handle of a gizmo must be finite numbers.");
    }
    if (direction.getLength() <= 0.0F) {
        throw std::invalid_argument("The direction of a point handle of a gizmo cannot have a length of 0.");
    }
    if (!modes.move && !modes.rotate && !modes.scale) {
        throw std::invalid_argument("A point handle of a gizmo needs at least one of the modes \"move\", \"rotate\" and \"scale\" to show in.");
    }
    if (!(std::isfinite(radius) && radius > 0.0F)) {
        throw std::invalid_argument("The radius of a point handle of a gizmo must be a finite number above 0.");
    }

    math::ColorCheck::check(color, "color", "a point handle of a gizmo");
}

GizmoPointHandle::GizmoPointHandle(const Options& value) : options(value) {
    options.check();
    options.direction = options.direction.getNormalized();
}

void GizmoPointHandle::setPoint(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The point of a point handle of a gizmo must be finite numbers.");
    }

    options.point = value;
}

void GizmoPointHandle::setAnchor(const std::optional<math::Vec3>& value) {
    if (value && !value->isFinite()) {
        throw std::invalid_argument("The anchor of a point handle of a gizmo must be finite numbers.");
    }

    options.anchor = value;
}

bool GizmoPointHandle::isShown(GizmoMode mode) const noexcept {
    switch (mode) {
    case GizmoMode::Move:
        return options.modes.move;
    case GizmoMode::Rotate:
        return options.modes.rotate;
    case GizmoMode::Scale:
        break;
    }

    return options.modes.scale;
}

float GizmoPointHandle::getOpacity(const Context& context) const {
    if (!isShown(context.mode) || !context.view->project(options.point)) {
        return 0.0F;
    }

    return 1.0F;
}

std::optional<float> GizmoPointHandle::getDistance(const Context& context, const math::Ray3D& ray) const {
    const std::optional<float> distance = GizmoDrag::getPointDistance(*context.view, ray, options.point);
    if (!distance) {
        return std::nullopt;
    }

    return std::max(0.0F, *distance - options.radius);
}

std::optional<math::Vec2> GizmoPointHandle::getGrabPoint(const Context& context) const {
    return context.view->project(options.point);
}

// The plane of a drag on the view faces the eye where the drag starts and keeps that turn until it ends.
void GizmoPointHandle::begin(const Context& context, const math::Ray3D& ray, bool) {
    startPoint = options.point;
    startRay = ray;
    startNormal = options.constraint == Constraint::View ? context.view->getDirection(options.point) : options.direction;
}

bool GizmoPointHandle::drag(const Context& context, const math::Ray3D& ray) {
    math::Vec3 next = startPoint;
    if (options.constraint == Constraint::Axis) {
        const std::optional<float> along = GizmoDrag::getAxisTravel(startPoint, options.direction, startRay, ray);
        if (!along) {
            return false;
        }

        next = startPoint + options.direction * GizmoDrag::snap(*along, context.moveStep);
    } else {
        const std::optional<math::Vec3> moved = GizmoDrag::getPlaneTravel(startPoint, startNormal, startRay, ray);
        if (!moved) {
            return false;
        }

        next = startPoint + *moved;
    }

    const bool changed = next != options.point;
    options.point = next;
    return changed;
}

void GizmoPointHandle::end() {}

void GizmoPointHandle::draw(const Context& context, State state, float opacity, std::vector<GizmoPiece>& pieces) const {
    const float unit = context.view->getUnitLength(options.point);
    const math::Color color = shade(options.color, state, opacity);
    if (options.anchor) {
        const math::Vec3 along = options.point - *options.anchor;
        const float length = along.getLength();
        if (length > 0.0F) {
            const auto [first, second] = GizmoDrag::getRingBasis(along / length);
            const float radius = kLineRadius * context.view->getUnitLength(*options.anchor);
            const math::Mat4 line = math::Mat4::fromColumns(math::Vec4::fromVec3(first * radius, 0.0F), math::Vec4::fromVec3(second * radius, 0.0F), math::Vec4::fromVec3(along, 0.0F), math::Vec4::fromVec3(*options.anchor, 1.0F));
            pieces.push_back({.shape = GizmoPiece::Shape::Line, .transform = line, .color = color, .tube = 0.0F});
        }
    }

    const float radius = options.radius * unit;
    pieces.push_back({.shape = GizmoPiece::Shape::Sphere, .transform = math::Mat4::compose(options.point, math::Quat::identity(), {radius, radius, radius}), .color = color, .tube = 0.0F});
}

} // namespace haylen::graphics
