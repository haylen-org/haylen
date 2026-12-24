#include "haylen/3d/gltf/Draco3DPlugin.hpp"

#include "3d/gltf/DracoMeshEncoder3D.hpp"

namespace haylen::gltf {

Draco3DPlugin::Draco3DPlugin() : encoder(std::make_unique<DracoMeshEncoder3D>()) {}

Draco3DPlugin::~Draco3DPlugin() = default;

void Draco3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.gltf.draco");
    definition.setName("Draco");
    definition.provide(*encoder);
}

} // namespace haylen::gltf
