#pragma once

#include <memory>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/ScreenCanvas2D.hpp"
#include "haylen/plugins/Plugin.hpp"

namespace haylen::plugins {

// Owns the 2D renderer of the engine, which every 2D module and the UI draw through, adds it to the frame composer as a source of the frame and gives the composer the canvas of the screen that the parts of the engine without a dimension draw on. A plugin draws in 2D through `getRenderer`.
class Graphics2DPlugin final : public Plugin {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "graphics2d";
    }
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Throws `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] graphics2d::Renderer2D& getRenderer() const;

  private:
    std::unique_ptr<graphics2d::Renderer2D> renderer;
    std::unique_ptr<graphics2d::ScreenCanvas2D> screenCanvas;
};

} // namespace haylen::plugins
