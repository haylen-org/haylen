#include "3d/spatial/Spatial3DPlugin.hpp"

#include "haylen/3d/spatial/Indexes3DClient.hpp"

namespace haylen::spatial3d {

void Spatial3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.spatial3d");
    definition.setName("Spatial 3D");
    definition.provide(Indexes3DClient::kName, indexes.getObject());
}

void Spatial3DPlugin::start(core::Engine& engine) {
    indexes.start(engine);
}

} // namespace haylen::spatial3d
