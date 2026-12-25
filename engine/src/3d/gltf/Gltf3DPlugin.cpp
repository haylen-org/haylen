#include "haylen/3d/gltf/Gltf3DPlugin.hpp"

#include "3d/gltf/ExtensionsService3D.hpp"
#include "haylen/3d/gltf/Extensions3DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::gltf {

Gltf3DPlugin::Gltf3DPlugin() : service(std::make_unique<ExtensionsService3D>(extensions)) {}

Gltf3DPlugin::~Gltf3DPlugin() = default;

void Gltf3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.gltf");
    definition.setName("glTF");
    definition.provide(*this);
    definition.provide(Extensions3DClient::kName, service->getObject());
}

void Gltf3DPlugin::start(core::Engine& engine) {
    service->start(core::Owners(engine.getKernel()));
}

void Gltf3DPlugin::stop(core::Engine&) {
    service->stop();
}

} // namespace haylen::gltf
