#pragma once

#include <string_view>

#include "haylen/graphics/ScreenCanvas.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// The canvas of the screen that the 2D renderer draws, in the screen canvases of the 2D renderer.
class ScreenCanvas2D final : public graphics::ScreenCanvas {
  public:
    explicit ScreenCanvas2D(Renderer2D& drawing) noexcept : renderer(drawing) {}

    void begin(const Options& options) override;
    [[nodiscard]] math::Rect2D getBounds() const override;
    void drawRect(const math::Rect2D& rect, math::Color color) override;
    void drawRectOutline(const math::Rect2D& rect, float thickness, math::Color color) override;
    void drawLine(math::Vec2 from, math::Vec2 to, float thickness, math::Color color) override;
    void drawPanel(const Panel& panel) override;
    void drawText(text::FontFamily& family, std::string_view content, math::Vec2 position, const text::Style& style) override;
    void drawImage(const graphics::Texture& texture, const math::Rect2D& area, graphics::BlendMode::Type blend, math::Color color) override;
    void pushClip(const math::Rect2D& rect) override;
    void popClip() override;

  private:
    Renderer2D& renderer;
};

} // namespace haylen::graphics2d
