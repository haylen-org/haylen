#include "haylen/3d/nodes/Path3D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/nodes/PathComponent3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::nodes3d {

Path3D::Path3D(nodes::Component path) : component(std::move(path)) {
    if (dynamic_cast<const PathComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("A path needs a component of the type \"path3d\".");
    }
}

std::shared_ptr<const math::Spline3D> Path3D::getSpline() const {
    const std::shared_ptr<const PathCurve3D> curve = PathComponent3D::findCurve(component);
    return curve ? std::shared_ptr<const math::Spline3D>(curve, &curve->getSpline()) : nullptr;
}

void Path3D::setSpline(const math::Spline3D& spline) const {
    PathComponent3D::setSpline(component, spline);
}

float Path3D::getLength() const {
    const std::shared_ptr<const PathCurve3D> curve = PathComponent3D::findCurve(component);
    return curve ? curve->getLength() : 0.0F;
}

Path3D::Place Path3D::getPlace(float distance) const {
    if (!std::isfinite(distance)) {
        throw std::invalid_argument("The distance along a path must be a finite number.");
    }

    const PathCurve3D::Place place = requireCurve()->getPlace(distance);
    const Node3D node = Node3D::from(component.getNode());
    const math::Mat4 world = node.getWorldMatrix();
    if (!world.isInvertible()) {
        return {.position = world.apply(place.position), .rotation = node.getWorldRotation() * math::Quat::lookRotation(place.forward, place.up)};
    }

    return {.position = world.apply(place.position), .rotation = math::Quat::lookRotation(world.applyVector(place.forward), world.applyVector(place.up))};
}

float Path3D::getClosestDistance(math::Vec3 point) const {
    if (!point.isFinite()) {
        throw std::invalid_argument("The point near a path must hold finite numbers.");
    }

    return requireCurve()->getClosestDistance(Node3D::from(component.getNode()).toLocal(point));
}

std::shared_ptr<const PathCurve3D> Path3D::requireCurve() const {
    std::shared_ptr<const PathCurve3D> curve = PathComponent3D::findCurve(component);
    if (!curve) {
        throw std::logic_error("The path of \"" + component.getNode().getPath() + "\" has no points. Give it \"points\" first.");
    }

    return curve;
}

} // namespace haylen::nodes3d
