#pragma once

#include <memory>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/ScreenCanvas2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::plugins {

// Owns the 2D renderer of the engine, which every 2D module and the UI draw through, adds it to the frame composer as a source of the frame gives the composer the canvas of the screen that the parts of the engine without a dimension draw on, and offers the scene manager every kind of `graphics2d::SceneTransition` by its name. A plugin draws in 2D through `getRenderer`.
class Graphics2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.graphics2d.Graphics2DPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Throws `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] graphics2d::Renderer2D& getRenderer() const;

  private:
    std::unique_ptr<graphics2d::Renderer2D> renderer;
    std::unique_ptr<graphics2d::ScreenCanvas2D> screenCanvas;
    std::vector<core::Connection> effects;
};

} // namespace haylen::plugins
