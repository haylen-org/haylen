#include "3d/graphics/FogVolumeComponent3D.hpp"

#include <utility>

#include "haylen/3d/nodes/NodeTree3D.hpp"

namespace haylen::graphics3d {

FogVolumeComponent3D::FogVolumeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)) {}

void FogVolumeComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Volume = lighting3d::FogVolume3D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("FogVolumeComponent3D");
    type.defaults();
    type.nested<&Settings::value, &Volume::shape>("shape", {.flags = saved});
    type.nested<&Settings::value, &Volume::size>("size", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::value, &Volume::density>("density", {.flags = animated});
    type.nested<&Settings::value, &Volume::fadeDistance>("fadeDistance", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::value, &Volume::color>("color", {.flags = animated});
    type.nested<&Settings::value, &Volume::intensity>("intensity", {.flags = animated});
    type.nested<&Settings::value, &Volume::environment>("environment", {.flags = animated});
    type.nested<&Settings::value, &Volume::scattering>("scattering", {.flags = animated});
    type.nested<&Settings::value, &Volume::tint>("tint", {.flags = animated});
    type.nested<&Settings::value, &Volume::anisotropy>("anisotropy", {.flags = animated});
    type.nested<&Settings::value, &Volume::noise>("noise", {.flags = animated});
    type.nested<&Settings::value, &Volume::noiseSize>("noiseSize", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::value, &Volume::noiseVelocity>("noiseVelocity", {.flags = saved, .unit = "meters per second"});
    type.nested<&Settings::value, &Volume::layers>("layers", {.flags = saved});
    type.nested<&Settings::value, &Volume::visible>("visible", {.flags = saved});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> FogVolumeComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, meshes, static_cast<nodes3d::NodeTree3D&>(tree));
}

} // namespace haylen::graphics3d
