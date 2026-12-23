#include "haylen/3d/gltf/DracoPlugin.hpp"

#include "3d/gltf/DracoMeshEncoder.hpp"

namespace haylen::gltf {

DracoPlugin::DracoPlugin() : encoder(std::make_unique<DracoMeshEncoder>()) {}

DracoPlugin::~DracoPlugin() = default;

void DracoPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.gltf.draco");
    definition.setName("Draco");
    definition.provide(*encoder);
}

} // namespace haylen::gltf
