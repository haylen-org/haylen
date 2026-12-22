#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::navigation3d::recast {

// The built-in plugin `haylen.navigation3d.recast`, which adds the backend `recast` of 3D navigation, built on Recast and Detour, to the backends of `navigation3d::Navigation3DPlugin` as it starts, where it is the selected one unless a plugin selects another. An app that brings a backend of its own and removes this plugin in the `engine` section of `haylen.json` leaves Recast and Detour out of its binary.
class Recast3DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    HaylenObject navigationObject{};
};

} // namespace haylen::navigation3d::recast
