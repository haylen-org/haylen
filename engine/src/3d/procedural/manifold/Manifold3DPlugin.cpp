#include "haylen/3d/procedural/manifold/Manifold3DPlugin.hpp"

#include "3d/procedural/manifold/ManifoldBoolean3D.hpp"
#include "haylen/3d/procedural/Booleans3DClient.hpp"

namespace haylen::procedural3d::manifold {

Manifold3DPlugin::Manifold3DPlugin() : boolean(std::make_unique<ManifoldBoolean3D>()) {}

Manifold3DPlugin::~Manifold3DPlugin() = default;

void Manifold3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.procedural3d.manifold");
    definition.setName("Manifold");
    definition.require(Booleans3DClient::kName, booleansObject);
}

// The boolean lives as long as the plugin, which outlives the registry of the plugin that it requires, so it joins without an owner.
void Manifold3DPlugin::start(core::Engine&) {
    static_cast<void>(Booleans3DClient(booleansObject).add(boolean->getClient(), 0));
}

} // namespace haylen::procedural3d::manifold
