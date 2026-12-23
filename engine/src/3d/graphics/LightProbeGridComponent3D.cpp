#include "3d/graphics/LightProbeGridComponent3D.hpp"

#include <utility>

#include "haylen/3d/nodes/NodeTree3D.hpp"

namespace haylen::graphics3d {

LightProbeGridComponent3D::LightProbeGridComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)) {}

void LightProbeGridComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Grid = lighting3d::LightProbeGrid3D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("LightProbeGridComponent3D");
    type.defaults();
    type.nested<&Settings::value, &Grid::size>("size", {.flags = animated, .unit = "meters"});
    type.property<&Settings::getCounts, &Settings::setCounts>("counts", {.flags = saved});
    type.nested<&Settings::value, &Grid::blendDistance>("blendDistance", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::value, &Grid::normalBias>("normalBias", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::value, &Grid::intensity>("intensity", {.flags = animated});
    type.nested<&Settings::value, &Grid::priority>("priority", {.flags = saved});
    type.nested<&Settings::value, &Grid::resolution>("resolution", {.flags = saved});
    type.nested<&Settings::value, &Grid::update>("update", {.flags = saved});
    type.nested<&Settings::value, &Grid::updateInterval>("updateInterval", {.flags = saved, .unit = "seconds"});
    type.nested<&Settings::value, &Grid::probesPerFrame>("probesPerFrame", {.flags = saved});
    type.nested<&Settings::value, &Grid::bounces>("bounces", {.flags = saved});
    type.nested<&Settings::value, &Grid::levels>("levels", {.flags = saved});
    type.nested<&Settings::value, &Grid::raysPerProbe>("raysPerProbe", {.flags = saved});
    type.nested<&Settings::value, &Grid::hysteresis>("hysteresis", {.flags = saved});
    type.nested<&Settings::value, &Grid::layers>("layers", {.flags = saved});
    type.nested<&Settings::value, &Grid::captureLayers>("captureLayers", {.flags = saved});
    type.nested<&Settings::value, &Grid::nearPlane>("nearPlane", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::value, &Grid::farPlane>("farPlane", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::value, &Grid::clearColor>("clearColor", {.flags = saved});
    type.nested<&Settings::value, &Grid::visible>("visible", {.flags = saved});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> LightProbeGridComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, meshes, static_cast<nodes3d::NodeTree3D&>(tree));
}

} // namespace haylen::graphics3d
