#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/ui/Gui.hpp"
#include "play/Run.hpp"

namespace marble {

// What shows over a run: the clock, the coins, the pause button, the touch controls and a line of news.
class Hud final {
  public:
    Hud(haylen::core::Engine& engine, const std::shared_ptr<haylen::core::Scene>& scene);

    haylen::core::Signal<> pausePressed;

    void show(const Run& run);
    void say(const haylen::core::Json& text, float seconds);
    void update(float seconds);

    // Covers the world with the color of the clouds, from 0 to 1, while the marble goes back.
    void cover(float share);

  private:
    [[nodiscard]] static haylen::core::Json makeTree();
    [[nodiscard]] static haylen::core::Json makeCount(std::string_view id, std::string_view icon, float width);
    [[nodiscard]] static haylen::core::Json makeShade(float opacity);

    std::shared_ptr<haylen::ui::Gui> gui;
    haylen::core::ScopedConnection listening;
    std::string time;
    std::string coins;
    float newsLeft = 0.0F;
    float covered = 0.0F;
};

} // namespace marble
