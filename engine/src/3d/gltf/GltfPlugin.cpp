#include "haylen/3d/gltf/GltfPlugin.hpp"

namespace haylen::gltf {

void GltfPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.gltf");
    definition.setName("glTF");
    definition.provide(*this);
}

} // namespace haylen::gltf
