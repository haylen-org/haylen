#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::physics2d::box2d {

// The built-in plugin `haylen.physics2d.box2d`, which adds the backend `box2d` of 2D physics, built on Box2D, to the backends of `physics2d::Physics2DPlugin` as it starts. An app that brings a backend of its own and removes this plugin in the `engine` section of `haylen.json` leaves Box2D out of its binary.
class Box2DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    HaylenObject physicsObject{};
};

} // namespace haylen::physics2d::box2d
