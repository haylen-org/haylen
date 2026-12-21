#include "2d/spatial/Spatial2DPlugin.hpp"

#include "haylen/2d/spatial/Indexes2DClient.hpp"

namespace haylen::spatial2d {

void Spatial2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.spatial2d");
    definition.setName("Spatial 2D");
    definition.provide(Indexes2DClient::kName, indexes.getObject());
}

void Spatial2DPlugin::start(core::Engine& engine) {
    indexes.start(engine);
}

} // namespace haylen::spatial2d
