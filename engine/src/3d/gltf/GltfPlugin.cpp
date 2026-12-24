#include "haylen/3d/gltf/GltfPlugin.hpp"

#include "3d/gltf/ExtensionsService.hpp"
#include "haylen/3d/gltf/ExtensionsClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::gltf {

GltfPlugin::GltfPlugin() : service(std::make_unique<ExtensionsService>(extensions)) {}

GltfPlugin::~GltfPlugin() = default;

void GltfPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.gltf");
    definition.setName("glTF");
    definition.provide(*this);
    definition.provide(ExtensionsClient::kName, service->getObject());
}

void GltfPlugin::start(core::Engine& engine) {
    service->start(engine.getKernel().getLifetimes());
}

void GltfPlugin::stop(core::Engine&) {
    service->stop();
}

} // namespace haylen::gltf
