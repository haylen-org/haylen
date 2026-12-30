#include "haylen/2d/navigation/delaunay/Delaunay2DPlugin.hpp"

#include <memory>

#include "2d/navigation/delaunay/Backend2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::navigation2d::delaunay {

void Delaunay2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.navigation2d.delaunay");
    definition.setName("Delaunay triangulation");
    definition.require(Navigation2DPlugin::kService, navigationObject);
}

void Delaunay2DPlugin::start(core::Engine& engine) {
    engine.getService<Navigation2DPlugin>().getBackends().add(std::make_shared<Backend2D>(), getLifetime());
}

} // namespace haylen::navigation2d::delaunay
