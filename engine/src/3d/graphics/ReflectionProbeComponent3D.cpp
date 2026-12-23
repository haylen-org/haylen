#include "3d/graphics/ReflectionProbeComponent3D.hpp"

#include <cmath>
#include <memory>
#include <utility>

#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

ReflectionProbeComponent3D::ReflectionProbeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)) {}

void ReflectionProbeComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Probe = lighting3d::ReflectionProbe3D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("ReflectionProbeComponent3D");
    type.defaults();
    type.nested<&Settings::probe, &Probe::size>("size", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::probe, &Probe::captureOffset>("captureOffset", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::probe, &Probe::blendDistance>("blendDistance", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::probe, &Probe::boxProjection>("boxProjection", {.flags = saved});
    type.nested<&Settings::probe, &Probe::intensity>("intensity", {.flags = animated});
    type.nested<&Settings::probe, &Probe::priority>("priority", {.flags = saved});
    type.nested<&Settings::probe, &Probe::resolution>("resolution", {.flags = saved});
    type.nested<&Settings::probe, &Probe::update>("update", {.flags = saved});
    type.nested<&Settings::probe, &Probe::updateInterval>("updateInterval", {.flags = saved, .unit = "seconds"});
    type.nested<&Settings::probe, &Probe::facesPerFrame>("facesPerFrame", {.flags = saved});
    type.nested<&Settings::probe, &Probe::layers>("layers", {.flags = saved});
    type.nested<&Settings::probe, &Probe::captureLayers>("captureLayers", {.flags = saved});
    type.nested<&Settings::probe, &Probe::nearPlane>("nearPlane", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::probe, &Probe::farPlane>("farPlane", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::probe, &Probe::clearColor>("clearColor", {.flags = saved});
    type.nested<&Settings::probe, &Probe::visible>("visible", {.flags = saved});
}

lighting3d::ReflectionProbe3D ReflectionProbeComponent3D::placeAt(const lighting3d::ReflectionProbe3D& probe, const nodes3d::Node3D& node) {
    const math::Vec3 scale = node.getWorldScale();
    const math::Vec3 size{probe.size.x * std::abs(scale.x), probe.size.y * std::abs(scale.y), probe.size.z * std::abs(scale.z)};
    lighting3d::ReflectionProbe3D placed = probe;
    placed.position = node.getWorldPosition();
    placed.rotation = node.getWorldRotation();
    placed.captureOffset = {probe.captureOffset.x * scale.x, probe.captureOffset.y * scale.y, probe.captureOffset.z * scale.z};
    if (size.x > 0.0F && size.y > 0.0F && size.z > 0.0F) {
        placed.size = size;
    } else {
        placed.visible = false;
    }

    return placed;
}

std::pair<ReflectionProbeComponent3D::Pool&, std::size_t> ReflectionProbeComponent3D::locate(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return {static_cast<Pool&>(place.pool), place.index};
}

lighting3d::ReflectionProbe3D ReflectionProbeComponent3D::getReflectionProbe(const nodes::Component& component) {
    const auto [pool, index] = locate(component);
    return pool.at(index).settings.probe;
}

// A probe that fails its checks keeps the options it had, so it goes on lighting as it did.
void ReflectionProbeComponent3D::setReflectionProbe(const nodes::Component& component, const lighting3d::ReflectionProbe3D& probe) {
    static_cast<void>(lighting3d::ReflectionProbe3D::check(probe));
    const auto [pool, index] = locate(component);
    pool.at(index).settings.probe = probe;
    pool.apply(index);
}

void ReflectionProbeComponent3D::refreshReflectionProbe(const nodes::Component& component) {
    const auto [pool, index] = locate(component);
    pool.refresh(index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> ReflectionProbeComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

ReflectionProbeComponent3D::Pool::Pool(const ReflectionProbeComponent3D& probeType, nodes3d::NodeTree3D& owner) : ComponentPool(probeType), meshes(probeType.meshes), tree(owner) {}

ReflectionProbeComponent3D::Pool::~Pool() {
    releaseAll();
}

void ReflectionProbeComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
}

// The store runs no phase for a type without components, so a component that leaves takes its probe out of the world itself.
void ReflectionProbeComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

// A probe that has not joined a world yet takes the checks of the world now, so its values fail where they are written.
void ReflectionProbeComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    static_cast<void>(lighting3d::ReflectionProbe3D::check(entry.settings.probe));
    if (entry.instance && attached && entry.node.isValid()) {
        place(entry, entry.node.isWorldEnabled());
    }
}

// A clone holds the environment of its source too, which no property of the component names, and joins the world at the next run.
void ReflectionProbeComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    Settings settings = entries[index].settings;
    add(node);
    entries.back().settings = std::move(settings);
}

// A tree that changes its world takes its probes out of the world it left, and every probe joins the new world in the same run.
void ReflectionProbeComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<RenderWorld3D> world = meshes->find(tree);
    if (world != attached) {
        releaseAll();
        attached = world;
    }

    if (!world) {
        return;
    }

    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        place(entries[index], batch.active[index] != 0);
    }
}

// A probe that has not joined a world yet captures it once it does.
void ReflectionProbeComponent3D::Pool::refresh(std::size_t index) {
    const Entry& entry = entries[index];
    if (entry.instance && attached) {
        attached->refreshReflectionProbe(*entry.instance);
    }
}

void ReflectionProbeComponent3D::Pool::place(Entry& entry, bool active) {
    lighting3d::ReflectionProbe3D placed = placeAt(entry.settings.probe, entry.node);
    placed.visible = placed.visible && active;
    if (entry.instance) {
        attached->setReflectionProbe(*entry.instance, placed);
        return;
    }

    entry.instance = attached->addReflectionProbe(placed);
}

void ReflectionProbeComponent3D::Pool::releaseAll() {
    for (Entry& entry : entries) {
        release(entry);
    }
}

void ReflectionProbeComponent3D::Pool::release(Entry& entry) {
    if (entry.instance && attached) {
        attached->removeReflectionProbe(*entry.instance);
    }

    entry.instance.reset();
}

} // namespace haylen::graphics3d
