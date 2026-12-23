#pragma once

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::procedural3d {

// The built-in plugin `haylen.procedural3d`, whose library holds the generators of 3D content. The generators are plain classes that any thread calls, so the plugin runs nothing in a frame.
class Procedural3DPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
};

} // namespace haylen::procedural3d
