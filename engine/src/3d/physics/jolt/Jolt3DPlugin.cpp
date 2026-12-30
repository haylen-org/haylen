#include "haylen/3d/physics/jolt/Jolt3DPlugin.hpp"

#include <memory>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::physics3d::jolt {

void Jolt3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics3d.jolt");
    definition.setName("Jolt Physics");
    definition.require(Physics3DPlugin::kService, physicsObject);
}

void Jolt3DPlugin::start(core::Engine& engine) {
    engine.getService<Physics3DPlugin>().getBackends().add(std::make_shared<Backend3D>(), getLifetime());
}

} // namespace haylen::physics3d::jolt
