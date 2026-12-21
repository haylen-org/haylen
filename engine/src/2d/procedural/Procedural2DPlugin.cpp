#include "2d/procedural/Procedural2DPlugin.hpp"

#include "haylen/2d/procedural/Generators2DClient.hpp"

namespace haylen::procedural2d {

void Procedural2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.procedural2d");
    definition.setName("Procedural 2D");
    definition.provide(Generators2DClient::kName, generators.getObject());
}

} // namespace haylen::procedural2d
