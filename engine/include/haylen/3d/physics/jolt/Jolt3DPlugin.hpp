#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::physics3d::jolt {

// The built-in plugin `haylen.physics3d.jolt`, which adds the backend `jolt` of 3D physics, built on Jolt Physics, to the backends of `physics3d::Physics3DPlugin` as it starts, where it is the selected one unless a plugin selects another. An app that brings a backend of its own and removes this plugin in the `engine` section of `haylen.json` leaves Jolt Physics out of its binary.
class Jolt3DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    HaylenObject physicsObject{};
};

} // namespace haylen::physics3d::jolt
