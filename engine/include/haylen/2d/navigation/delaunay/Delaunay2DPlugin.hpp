#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::navigation2d::delaunay {

// The built-in plugin `haylen.navigation2d.delaunay`, which adds the backend `delaunay` of 2D navigation, built on a constrained Delaunay triangulation of the walkable polygons, to the backends of `navigation2d::Navigation2DPlugin` as it starts, where it is the selected one unless a plugin selects another. An app that brings a backend of its own and removes this plugin in the `engine` section of `haylen.json` leaves the triangulation out of its binary.
class Delaunay2DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    HaylenObject navigationObject{};
};

} // namespace haylen::navigation2d::delaunay
