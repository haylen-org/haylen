#pragma once

#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"

namespace marble {

// Haylen Marble: a glass marble rolls over islands in the sky. The app adds its two plugins, loads the look and the actions of the game and opens the menu.
class MarbleApp final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override;
    void start(haylen::core::Engine& engine) override;

  private:
    // The interface keeps its size in points on every screen, and a television, seen from the couch, draws it half as large again.
    static constexpr float kTelevisionScale = 1.5F;

    void loadInterface(haylen::core::Engine& engine);
};

} // namespace marble
