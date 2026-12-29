#include "haylen/2d/graphics/ScreenCanvas2D.hpp"

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics2d {

void ScreenCanvas2D::begin(const Options& options) {
    renderer.beginScreen({.order = options.order});
}

math::Rect2D ScreenCanvas2D::getBounds() const {
    return renderer.getCanvasBounds();
}

void ScreenCanvas2D::drawRect(const math::Rect2D& rect, math::Color color) {
    renderer.drawRect(rect, color);
}

void ScreenCanvas2D::drawRectOutline(const math::Rect2D& rect, float thickness, math::Color color) {
    renderer.drawRectOutline(rect, thickness, color);
}

void ScreenCanvas2D::drawLine(math::Vec2 from, math::Vec2 to, float thickness, math::Color color) {
    renderer.drawLine(from, to, thickness, color);
}

void ScreenCanvas2D::drawPanel(const Panel& panel) {
    renderer.drawShape({.bounds = panel.bounds, .radii = {panel.radius, panel.radius, panel.radius, panel.radius}, .color = panel.color, .borderWidth = panel.borderWidth, .borderColor = panel.borderColor});
}

void ScreenCanvas2D::drawText(text::FontFamily& family, std::string_view content, math::Vec2 position, const text::Style& style) {
    renderer.drawText(family, content, position, style);
}

void ScreenCanvas2D::drawImage(const graphics::Texture& texture, const math::Rect2D& area, graphics::BlendMode::Type blend, math::Color color) {
    renderer.draw({.texture = texture, .position = area.getMin(), .size = area.getSize(), .pivot = {0.0F, 0.0F}, .color = color, .order = {.blend = blend}});
}

void ScreenCanvas2D::pushClip(const math::Rect2D& rect) {
    renderer.pushClip(rect);
}

void ScreenCanvas2D::popClip() {
    renderer.popClip();
}

} // namespace haylen::graphics2d
