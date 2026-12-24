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

void Manifold3DPlugin::start(core::Engine&) {
    Booleans3DClient(booleansObject).add(boolean->getClient(), getOwner());
}

} // namespace haylen::procedural3d::manifold
