#include "haylen/3d/navigation/recast/Recast3DPlugin.hpp"

#include <memory>

#include "3d/navigation/recast/Backend3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::navigation3d::recast {

void Recast3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.navigation3d.recast");
    definition.setName("Recast and Detour");
    definition.require(Navigation3DPlugin::kService, navigationObject);
}

void Recast3DPlugin::start(core::Engine& engine) {
    engine.getService<Navigation3DPlugin>().getBackends().add(std::make_shared<Backend3D>(), getLifetime());
}

} // namespace haylen::navigation3d::recast
