#include "haylen/2d/physics/box2d/Box2DPlugin.hpp"

#include <memory>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::physics2d::box2d {

void Box2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics2d.box2d");
    definition.setName("Box2D");
    definition.require(Physics2DPlugin::kService, physicsObject);
}

void Box2DPlugin::start(core::Engine& engine) {
    engine.getService<Physics2DPlugin>().getBackends().add(std::make_shared<Backend2D>(), getLifetime());
}

} // namespace haylen::physics2d::box2d
