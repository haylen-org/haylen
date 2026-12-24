#include "graphics/TransformHandle.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {

TransformHandle::TransformHandle(Gizmo& owner, Part value) : gizmo(owner), part(value) {}

std::string_view TransformHandle::getName() const noexcept {
    return core::EnumNames<Part>::name(part);
}

GizmoMode TransformHandle::getMode() const noexcept {
    if (part <= Part::MoveView) {
        return GizmoMode::Move;
    }

    return part <= Part::RotateView ? GizmoMode::Rotate : GizmoMode::Scale;
}

TransformHandle::Kind TransformHandle::getKind() const noexcept {
    switch (part) {
    case Part::MoveX:
    case Part::MoveY:
    case Part::MoveZ:
    case Part::ScaleX:
    case Part::ScaleY:
    case Part::ScaleZ:
        return Kind::Axis;
    case Part::MoveYZ:
    case Part::MoveZX:
    case Part::MoveXY:
        return Kind::Plane;
    case Part::MoveView:
    case Part::ScaleUniform:
        return Kind::Center;
    case Part::RotateX:
    case Part::RotateY:
    case Part::RotateZ:
    case Part::RotateView:
        break;
    }

    return Kind::Ring;
}

int TransformHandle::getAxisIndex() const noexcept {
    switch (part) {
    case Part::MoveX:
    case Part::MoveYZ:
    case Part::RotateX:
    case Part::ScaleX:
        return 0;
    case Part::MoveY:
    case Part::MoveZX:
    case Part::RotateY:
    case Part::ScaleY:
        return 1;
    case Part::MoveZ:
    case Part::MoveXY:
    case Part::RotateZ:
    case Part::ScaleZ:
        return 2;
    case Part::MoveView:
    case Part::RotateView:
    case Part::ScaleUniform:
        break;
    }

    return -1;
}

// A plane shows while both of its axes show, and the handles of the center while their option is on.
bool TransformHandle::isEnabled() const noexcept {
    const Gizmo::Options& options = gizmo.getOptions();
    switch (getMode()) {
    case GizmoMode::Move:
        if (part == Part::MoveView) {
            return options.viewMove;
        }
        if (getKind() == Kind::Plane) {
            return hasAxis(options.moveAxes, (getAxisIndex() + 1) % 3) && hasAxis(options.moveAxes, (getAxisIndex() + 2) % 3);
        }
        return hasAxis(options.moveAxes, getAxisIndex());
    case GizmoMode::Rotate:
        return part == Part::RotateView ? options.viewRotate : hasAxis(options.rotateAxes, getAxisIndex());
    case GizmoMode::Scale:
        break;
    }

    return part == Part::ScaleUniform ? options.uniformScale : hasAxis(options.scaleAxes, getAxisIndex());
}

bool TransformHandle::hasAxis(const Gizmo::Axes& axes, int index) noexcept {
    return index == 0 ? axes.x : (index == 1 ? axes.y : axes.z);
}

math::Vec3 TransformHandle::getAxis(const Context& context, int index) const noexcept {
    const std::array<math::Vec3, 3> axes{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}};
    const math::Quat& axesTurn = getMode() == GizmoMode::Scale ? context.rotation : context.axes;
    return axesTurn.rotate(axes[static_cast<std::size_t>(index)]);
}

std::pair<math::Vec3, math::Vec3> TransformHandle::getPlaneAxes(const Context& context) const noexcept {
    const int index = getAxisIndex();
    return {getAxis(context, (index + 1) % 3), getAxis(context, (index + 2) % 3)};
}

std::optional<float> TransformHandle::getPlaneDistance(const Context& context, const math::Ray3D& ray) const {
    const auto [first, second] = getPlaneAxes(context);
    const math::Vec3 middle = context.origin + (first + second) * (kPlaneMiddle * context.size);
    const float half = kPlaneHalf * context.size;
    const std::optional<math::Vec3> through = GizmoDrag::cast(ray, math::Vec3::cross(first, second), middle);
    if (through) {
        const math::Vec3 offset = *through - middle;
        if (std::abs(math::Vec3::dot(offset, first)) <= half && std::abs(math::Vec3::dot(offset, second)) <= half) {
            return context.view->getUnitLength(*through) > 0.0F ? std::optional(0.0F) : std::nullopt;
        }
    }

    const std::array<math::Vec3, 4> corners{middle + (-first - second) * half, middle + (first - second) * half, middle + (first + second) * half, middle + (second - first) * half};
    std::optional<float> nearest;
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const std::optional<float> distance = GizmoDrag::getSegmentDistance(*context.view, ray, corners[corner], corners[(corner + 1) % corners.size()]);
        if (distance) {
            nearest = std::min(nearest.value_or(*distance), *distance);
        }
    }

    return nearest;
}

// The ring of the view turns around the line of sight, and the rings of the axes around their axes.
math::Vec3 TransformHandle::getRingAxis(const Context& context) const {
    if (part == Part::RotateView) {
        return context.view->getDirection(context.origin);
    }

    return getAxis(context, getAxisIndex());
}

float TransformHandle::getRingRadius(const Context& context) const noexcept {
    return (part == Part::RotateView ? kViewRingRadius : kRingRadius) * context.size;
}

float TransformHandle::getOpacity(const Context& context) const {
    if (context.mode != getMode() || !isEnabled()) {
        return 0.0F;
    }

    switch (getKind()) {
    case Kind::Axis:
        return GizmoDrag::getAxisOpacity(*context.view, context.origin, getAxis(context, getAxisIndex()), context.size);
    case Kind::Plane: {
        const auto [first, second] = getPlaneAxes(context);
        return GizmoDrag::getPlaneOpacity(*context.view, context.origin, first, second, context.size);
    }
    case Kind::Center:
    case Kind::Ring:
        break;
    }

    return context.view->project(context.origin) ? 1.0F : 0.0F;
}

std::optional<float> TransformHandle::getDistance(const Context& context, const math::Ray3D& ray) const {
    const GizmoView& view = *context.view;
    switch (getKind()) {
    case Kind::Axis: {
        const math::Vec3 axis = getAxis(context, getAxisIndex());
        const float end = getMode() == GizmoMode::Move ? kAxisEnd : kScaleEnd + kCubeHalf;
        return GizmoDrag::getSegmentDistance(view, ray, context.origin + axis * (kAxisStart * context.size), context.origin + axis * (end * context.size));
    }
    case Kind::Plane:
        return getPlaneDistance(context, ray);
    case Kind::Center: {
        const std::optional<float> distance = GizmoDrag::getPointDistance(view, ray, context.origin);
        if (!distance) {
            return std::nullopt;
        }

        const float radius = (part == Part::MoveView ? kDotRadius : kCenterCubeHalf) * context.size / context.unit;
        return std::max(0.0F, *distance - radius);
    }
    case Kind::Ring:
        break;
    }

    return GizmoDrag::getRingDistance(view, ray, context.origin, getRingAxis(context), getRingRadius(context));
}

std::optional<math::Vec2> TransformHandle::getGrabPoint(const Context& context) const {
    const GizmoView& view = *context.view;
    switch (getKind()) {
    case Kind::Axis: {
        const float end = getMode() == GizmoMode::Move ? kAxisEnd : kScaleEnd;
        return view.project(context.origin + getAxis(context, getAxisIndex()) * (end * context.size));
    }
    case Kind::Plane: {
        const auto [first, second] = getPlaneAxes(context);
        return view.project(context.origin + (first + second) * (kPlaneMiddle * context.size));
    }
    case Kind::Center:
        return view.project(context.origin);
    case Kind::Ring:
        break;
    }

    return GizmoDrag::getRingGrabPoint(view, context.origin, getRingAxis(context), getRingRadius(context));
}

void TransformHandle::begin(const Context& context, const math::Ray3D& ray, bool steered) {
    start = Start{.transform = gizmo.getTransform(), .ray = ray, .axis = {}, .first = {}, .second = {}, .size = context.size, .sizeUnits = context.size / context.unit};
    switch (getKind()) {
    case Kind::Axis:
        start.axis = getAxis(context, getAxisIndex());
        break;
    case Kind::Plane:
        start.axis = getAxis(context, getAxisIndex());
        std::tie(start.first, start.second) = getPlaneAxes(context);
        break;
    case Kind::Center:
        start.axis = context.view->getDirection(context.origin);
        break;
    case Kind::Ring:
        start.axis = getRingAxis(context);
        turn.begin(*context.view, context.origin, start.axis, getRingRadius(context), ray, steered);
        break;
    }
}

bool TransformHandle::drag(const Context& context, const math::Ray3D& ray) {
    switch (getMode()) {
    case GizmoMode::Move:
        return dragMove(context, ray);
    case GizmoMode::Rotate: {
        const float angle = GizmoDrag::snap(turn.follow(ray), context.rotateStep);
        math::Transform3D next = start.transform;
        next.rotation = (math::Quat::fromAxisAngle(start.axis, angle) * start.transform.rotation).getNormalized();
        const bool changed = !isSame(next, gizmo.getTransform());
        gizmo.setTransform(next);
        return changed;
    }
    case GizmoMode::Scale:
        break;
    }

    return dragScale(context, ray);
}

// A move in the space of the world snaps the coordinates that it moves to the grid, and a move along the axes of the target snaps its travel along each of them.
bool TransformHandle::dragMove(const Context& context, const math::Ray3D& ray) {
    const math::Vec3 origin = start.transform.position;
    const bool world = gizmo.getSpace() == Gizmo::Space::World;
    math::Vec3 travel{};
    switch (getKind()) {
    case Kind::Axis: {
        const std::optional<float> along = GizmoDrag::getAxisTravel(origin, start.axis, start.ray, ray);
        if (!along) {
            return false;
        }
        travel = start.axis * (world ? *along : GizmoDrag::snap(*along, context.moveStep));
        break;
    }
    case Kind::Plane: {
        const std::optional<math::Vec3> moved = GizmoDrag::getPlaneTravel(origin, start.axis, start.ray, ray);
        if (!moved) {
            return false;
        }
        travel = *moved;
        if (!world) {
            travel = start.first * GizmoDrag::snap(math::Vec3::dot(travel, start.first), context.moveStep) + start.second * GizmoDrag::snap(math::Vec3::dot(travel, start.second), context.moveStep);
        }
        break;
    }
    case Kind::Center:
    case Kind::Ring: {
        const std::optional<math::Vec3> moved = GizmoDrag::getPlaneTravel(origin, start.axis, start.ray, ray);
        if (!moved) {
            return false;
        }
        travel = *moved;
        if (!world && context.moveStep > 0.0F) {
            travel = {};
            for (int index = 0; index < 3; ++index) {
                const math::Vec3 axis = getAxis(context, index);
                travel += axis * GizmoDrag::snap(math::Vec3::dot(*moved, axis), context.moveStep);
            }
        }
        break;
    }
    }

    math::Transform3D next = start.transform;
    next.position = origin + travel;
    if (world && context.moveStep > 0.0F) {
        const int index = getAxisIndex();
        const bool center = getKind() == Kind::Center;
        const bool axis = getKind() == Kind::Axis;
        next.position.x = (center || (axis ? index == 0 : index != 0)) ? GizmoDrag::snap(next.position.x, context.moveStep) : next.position.x;
        next.position.y = (center || (axis ? index == 1 : index != 1)) ? GizmoDrag::snap(next.position.y, context.moveStep) : next.position.y;
        next.position.z = (center || (axis ? index == 2 : index != 2)) ? GizmoDrag::snap(next.position.z, context.moveStep) : next.position.z;
    }

    const bool changed = !isSame(next, gizmo.getTransform());
    gizmo.setTransform(next);
    return changed;
}

// A target that is mirrored along an axis has a negative scale there and stays mirrored.
float TransformHandle::scaleBy(float value, float factor, float step) noexcept {
    return std::copysign(std::max(GizmoDrag::snap(std::abs(value) * factor, step), kMinScale), value);
}

// The handle of an axis scales by the share of its own length that the ray travels along it, so dragging it its length again doubles the scale, and the cube of the center scales every axis by the travel of the ray on the plane that faces the eye, to the right and up on the screen, over the size of the gizmo.
bool TransformHandle::dragScale(const Context& context, const math::Ray3D& ray) {
    const GizmoView& view = *context.view;
    const math::Vec3 origin = start.transform.position;
    math::Transform3D next = start.transform;
    if (getKind() == Kind::Center) {
        const std::optional<math::Vec3> moved = GizmoDrag::getPlaneTravel(origin, start.axis, start.ray, ray);
        const std::optional<math::Vec2> from = view.project(origin);
        const std::optional<math::Vec2> to = moved ? view.project(origin + *moved) : std::nullopt;
        if (!from || !to) {
            return false;
        }

        const math::Vec2 travel = *to - *from;
        const float factor = 1.0F + (travel.x - travel.y) / start.sizeUnits;
        for (int index = 0; index < 3; ++index) {
            float& value = index == 0 ? next.scale.x : (index == 1 ? next.scale.y : next.scale.z);
            value = scaleBy(value, factor, context.scaleStep);
        }
    } else {
        const std::optional<float> along = GizmoDrag::getAxisTravel(origin, start.axis, start.ray, ray);
        if (!along) {
            return false;
        }

        const float factor = 1.0F + *along / (kScaleEnd * start.size);
        const int index = getAxisIndex();
        float& value = index == 0 ? next.scale.x : (index == 1 ? next.scale.y : next.scale.z);
        value = scaleBy(value, factor, context.scaleStep);
    }

    const bool changed = !isSame(next, gizmo.getTransform());
    gizmo.setTransform(next);
    return changed;
}

void TransformHandle::end() {}

void TransformHandle::draw(const Context& context, State state, float opacity, std::vector<GizmoPiece>& pieces) const {
    const int index = getAxisIndex();
    const math::Color base = index < 0 ? kViewColor : kAxisColors[static_cast<std::size_t>(index)];
    const math::Color color = shade(base, state, opacity);
    const float line = kLineRadius * context.unit;
    const float size = context.size;
    const math::Vec3 origin = context.origin;

    switch (getKind()) {
    case Kind::Axis: {
        const math::Vec3 axis = getAxis(context, index);
        if (state == State::Held) {
            pieces.push_back({.shape = GizmoPiece::Shape::Line, .transform = placeAlong(origin - axis * (kGuideLength * size), origin + axis * (kGuideLength * size), line * 0.5F), .color = base.withAlpha(kGuideOpacity * opacity), .tube = 0.0F});
        }

        if (getMode() == GizmoMode::Move) {
            const math::Vec3 neck = origin + axis * ((kAxisEnd - kHeadLength) * size);
            pieces.push_back({.shape = GizmoPiece::Shape::Line, .transform = placeAlong(origin + axis * (kAxisStart * size), neck, line), .color = color, .tube = 0.0F});
            pieces.push_back({.shape = GizmoPiece::Shape::Cone, .transform = placeAlong(neck, origin + axis * (kAxisEnd * size), kHeadRadius * size), .color = color, .tube = 0.0F});
            return;
        }

        const math::Vec3 tip = origin + axis * (kScaleEnd * size);
        pieces.push_back({.shape = GizmoPiece::Shape::Line, .transform = placeAlong(origin + axis * (kAxisStart * size), tip, line), .color = color, .tube = 0.0F});
        pieces.push_back({.shape = GizmoPiece::Shape::Cube, .transform = placeAt(tip, context.rotation, kCubeHalf * size), .color = color, .tube = 0.0F});
        return;
    }
    case Kind::Plane: {
        const auto [first, second] = getPlaneAxes(context);
        const math::Vec3 middle = origin + (first + second) * (kPlaneMiddle * size);
        pieces.push_back({.shape = GizmoPiece::Shape::Quad, .transform = placeAcross(middle, first, second, kPlaneHalf * size), .color = color.withAlpha(color.a * 0.7F), .tube = 0.0F});
        return;
    }
    case Kind::Center:
        if (part == Part::MoveView) {
            pieces.push_back({.shape = GizmoPiece::Shape::Sphere, .transform = placeAt(origin, math::Quat::identity(), kDotRadius * size), .color = color, .tube = 0.0F});
            return;
        }
        pieces.push_back({.shape = GizmoPiece::Shape::Cube, .transform = placeAt(origin, context.rotation, kCenterCubeHalf * size), .color = color, .tube = 0.0F});
        return;
    case Kind::Ring:
        break;
    }

    const float radius = getRingRadius(context);
    pieces.push_back({.shape = GizmoPiece::Shape::Ring, .transform = placeAround(origin, getRingAxis(context), radius), .color = color, .tube = kTubeRadius * context.unit / radius});
}

math::Mat4 TransformHandle::placeAlong(math::Vec3 from, math::Vec3 to, float radius) noexcept {
    const math::Vec3 along = to - from;
    const float length = along.getLength();
    const math::Vec3 direction = length > 0.0F ? along / length : math::Vec3{0.0F, 0.0F, 1.0F};
    const auto [first, second] = GizmoDrag::getRingBasis(direction);
    return math::Mat4::fromColumns(math::Vec4::fromVec3(first * radius, 0.0F), math::Vec4::fromVec3(second * radius, 0.0F), math::Vec4::fromVec3(along, 0.0F), math::Vec4::fromVec3(from, 1.0F));
}

math::Mat4 TransformHandle::placeAt(math::Vec3 center, const math::Quat& rotation, float radius) noexcept {
    return math::Mat4::compose(center, rotation, {radius, radius, radius});
}

math::Mat4 TransformHandle::placeAround(math::Vec3 center, math::Vec3 axis, float radius) noexcept {
    const auto [first, second] = GizmoDrag::getRingBasis(axis);
    return math::Mat4::fromColumns(math::Vec4::fromVec3(first * radius, 0.0F), math::Vec4::fromVec3(second * radius, 0.0F), math::Vec4::fromVec3(axis * radius, 0.0F), math::Vec4::fromVec3(center, 1.0F));
}

math::Mat4 TransformHandle::placeAcross(math::Vec3 center, math::Vec3 first, math::Vec3 second, float half) noexcept {
    const math::Vec3 normal = math::Vec3::cross(first, second);
    return math::Mat4::fromColumns(math::Vec4::fromVec3(first * half, 0.0F), math::Vec4::fromVec3(second * half, 0.0F), math::Vec4::fromVec3(normal * half, 0.0F), math::Vec4::fromVec3(center, 1.0F));
}

bool TransformHandle::isSame(const math::Transform3D& first, const math::Transform3D& second) noexcept {
    return first.position == second.position && first.rotation == second.rotation && first.scale == second.scale;
}

} // namespace haylen::graphics
