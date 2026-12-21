#pragma once

#include "2d/spatial/Indexes2DService.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::spatial2d {

// The built-in plugin `haylen.spatial2d`, which provides the spatial indexes of 2D of `haylen.spatial2d.Indexes2D` to plugins of every language.
class Spatial2DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    Indexes2DService indexes;
};

} // namespace haylen::spatial2d
