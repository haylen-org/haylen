#include "3d/graphics/ReflectionProbeComponent3D.hpp"

#include <utility>

#include "haylen/3d/nodes/NodeTree3D.hpp"

namespace haylen::graphics3d {

ReflectionProbeComponent3D::ReflectionProbeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)) {}

void ReflectionProbeComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Probe = lighting3d::ReflectionProbe3D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("ReflectionProbeComponent3D");
    type.defaults();
    type.nested<&Settings::value, &Probe::size>("size", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::value, &Probe::captureOffset>("captureOffset", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::value, &Probe::blendDistance>("blendDistance", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::value, &Probe::boxProjection>("boxProjection", {.flags = saved});
    type.nested<&Settings::value, &Probe::intensity>("intensity", {.flags = animated});
    type.nested<&Settings::value, &Probe::priority>("priority", {.flags = saved});
    type.nested<&Settings::value, &Probe::resolution>("resolution", {.flags = saved});
    type.nested<&Settings::value, &Probe::update>("update", {.flags = saved});
    type.nested<&Settings::value, &Probe::updateInterval>("updateInterval", {.flags = saved, .unit = "seconds"});
    type.nested<&Settings::value, &Probe::facesPerFrame>("facesPerFrame", {.flags = saved});
    type.nested<&Settings::value, &Probe::layers>("layers", {.flags = saved});
    type.nested<&Settings::value, &Probe::captureLayers>("captureLayers", {.flags = saved});
    type.nested<&Settings::value, &Probe::nearPlane>("nearPlane", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::value, &Probe::farPlane>("farPlane", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::value, &Probe::clearColor>("clearColor", {.flags = saved});
    type.nested<&Settings::value, &Probe::turnsEnvironment>("turnsEnvironment", {.flags = saved});
    type.nested<&Settings::value, &Probe::visible>("visible", {.flags = saved});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> ReflectionProbeComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, meshes, static_cast<nodes3d::NodeTree3D&>(tree));
}

} // namespace haylen::graphics3d
