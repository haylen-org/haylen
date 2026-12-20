#include "haylen/plugins/GltfPlugin.hpp"

namespace haylen::plugins {

void GltfPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.gltf");
    definition.setName("glTF");
    definition.provide(*this);
}

} // namespace haylen::plugins
