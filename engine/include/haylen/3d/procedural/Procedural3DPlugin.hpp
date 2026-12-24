#pragma once

#include <memory>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::procedural3d {

class Booleans3DService;
class Generators3DService;

// The built-in plugin `haylen.procedural3d`, whose library holds the generators of 3D content and which provides the registry of the booleans of meshes, `haylen.procedural3d.Booleans3D`, and the generators of plugins, `haylen.procedural3d.Generators3D`. The generators are plain classes that any thread calls, so the plugin runs nothing in a frame.
class Procedural3DPlugin final : public core::Plugin {
  public:
    Procedural3DPlugin();
    ~Procedural3DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

  private:
    std::unique_ptr<Booleans3DService> booleans;
    std::unique_ptr<Generators3DService> generators;
};

} // namespace haylen::procedural3d
