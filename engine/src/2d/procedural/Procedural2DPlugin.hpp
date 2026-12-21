#pragma once

#include "2d/procedural/Generators2DService.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::procedural2d {

// The built-in plugin `haylen.procedural2d`, which provides the generators of 2D maps of `haylen.procedural2d.Generators2D` to plugins of every language.
class Procedural2DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;

  private:
    Generators2DService generators;
};

} // namespace haylen::procedural2d
