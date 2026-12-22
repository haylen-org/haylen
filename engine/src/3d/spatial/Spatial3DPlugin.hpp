#pragma once

#include "3d/spatial/Indexes3DService.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::spatial3d {

// The built-in plugin `haylen.spatial3d`, which provides the spatial indexes of 3D of `haylen.spatial3d.Indexes3D` to plugins of every language.
class Spatial3DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    Indexes3DService indexes;
};

} // namespace haylen::spatial3d
