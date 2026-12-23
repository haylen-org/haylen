#include "3d/nodes/PathComponent3D.hpp"

#include <utility>

#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes3d {

PathComponent3D::PathComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Settings>()) {}

void PathComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("PathComponent3D");
    type.defaults();
    type.field<&Settings::points>("points", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::kind>("kind", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::closed>("closed", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::alpha>("alpha", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::tension>("tension", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::weights>("weights", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::knots>("knots", {.flags = saved});
    type.nested<&Settings::curve, &math::Spline3D::Options::degree>("degree", {.flags = saved});
    type.field<&Settings::tilts>("tilts", {.flags = saved, .unit = "radians"});
    type.field<&Settings::orientation>("orientation", {.flags = saved});
}

std::shared_ptr<const PathCurve3D> PathComponent3D::findCurve(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<Pool&>(place.pool).at(place.index).curve;
}

// The knots and the weights of a curve that is no NURBS curve follow from its points, so only a NURBS curve hands them over.
void PathComponent3D::setSpline(const nodes::Component& component, const math::Spline3D& spline) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    Settings& settings = pool.at(place.index).settings;
    Settings previous = settings;
    settings.points = spline.getPoints();
    settings.curve = {.kind = spline.getKind(), .closed = spline.isClosed(), .alpha = spline.getAlpha(), .tension = spline.getTension()};
    if (spline.getKind() == math::Spline3D::Kind::Nurbs) {
        settings.curve.weights = spline.getWeights();
        settings.curve.knots = spline.getKnots();
        settings.curve.degree = spline.getDegree();
    }

    try {
        pool.apply(place.index);
    } catch (...) {
        settings = std::move(previous);
        throw;
    }
}

std::unique_ptr<nodes::ComponentPool> PathComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void PathComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = Node3D::from(node)});
}

void PathComponent3D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void PathComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    entry.curve = settings.points.empty() ? nullptr : std::make_shared<const PathCurve3D>(math::Spline3D(settings.points, settings.curve), settings.orientation, settings.tilts);
}

} // namespace haylen::nodes3d
