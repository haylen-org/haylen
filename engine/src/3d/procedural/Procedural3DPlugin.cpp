#include "haylen/3d/procedural/Procedural3DPlugin.hpp"

#include "3d/procedural/Booleans3DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::procedural3d {

Procedural3DPlugin::Procedural3DPlugin() : booleans(std::make_unique<Booleans3DService>()) {}

Procedural3DPlugin::~Procedural3DPlugin() = default;

void Procedural3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.procedural3d");
    definition.setName("Procedural 3D");
    definition.provide(Booleans3DClient::kName, booleans->getObject());
}

void Procedural3DPlugin::start(core::Engine& engine) {
    booleans->start(engine.getKernel().getLifetimes().getClient());
}

void Procedural3DPlugin::stop(core::Engine&) {
    booleans->stop();
}

} // namespace haylen::procedural3d
