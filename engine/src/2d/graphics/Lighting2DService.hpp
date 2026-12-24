#pragma once

#include <cstdint>

#include "haylen/2d/lighting/Lighting2DClient.hpp"
#include "haylen/2d/lighting/Lighting2DProvider.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

class Graphics2DPlugin;

// The provider of `haylen.lighting2d.Lighting2D`, which tells plugins the light that the nodes of a tree leave at a point through `Graphics2DPlugin::illuminate`.
class Lighting2DService final : public lighting2d::Lighting2DProvider {
  public:
    explicit Lighting2DService(Graphics2DPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose worlds hold the trees, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] math::Color illuminate(std::uint64_t tree, math::Vec2 point, const lighting2d::Lighting2DClient::Query& query) override;

  private:
    Graphics2DPlugin& plugin;
    core::Engine* engine = nullptr;
};

} // namespace haylen::graphics2d
