#pragma once

#include <memory>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::procedural3d {
class Boolean3DProvider;
}

namespace haylen::procedural3d::manifold {

// The built-in plugin `haylen.procedural3d.manifold`, which adds the boolean of closed meshes built on Manifold to `haylen.procedural3d.Booleans3D`. It is off until the `engine.add` of `haylen.json` names it, so an app that combines no meshes carries none of it.
class Manifold3DPlugin final : public core::Plugin {
  public:
    Manifold3DPlugin();
    ~Manifold3DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    std::unique_ptr<Boolean3DProvider> boolean;
    HaylenObject booleansObject{};
};

} // namespace haylen::procedural3d::manifold
