#include "ui/ContractPainter.hpp"

#include <array>

#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void ContractPainter::fillRect(math::Rect2D bounds, float radius, math::Color color) noexcept {
    painter.drawShape({.bounds = bounds, .radii = {radius, radius, radius, radius}, .color = color});
}

void ContractPainter::strokeRect(math::Rect2D bounds, float radius, float width, math::Color color) noexcept {
    painter.drawShape({.bounds = bounds, .radii = {radius, radius, radius, radius}, .color = math::Color::transparent(), .borderWidth = width, .borderColor = color});
}

void ContractPainter::fillCircle(math::Vec2 center, float radius, math::Color color) noexcept {
    painter.drawShape({.kind = graphics2d::Shape::Kind::Ellipse, .bounds = math::Rect2D::fromCenter(center, {radius * 2.0F, radius * 2.0F}), .color = color});
}

void ContractPainter::drawLine(math::Vec2 from, math::Vec2 to, float width, math::Color color) noexcept {
    Widgets::line(painter, from, to, width, color);
}

void ContractPainter::drawText(math::Rect2D bounds, std::string_view text, math::Color color) {
    Typography::drawAligned(painter, context, Theme::Font::Body, bounds, color, text, Alignment::Start);
}

// A picture that still loads draws nothing, and the node draws it once it arrived, as the pictures of the built-in kinds do.
void ContractPainter::drawImage(std::string_view path, math::Rect2D bounds, math::Color tint) {
    const graphics::Texture texture = context.getImage(path, bounds.getSize());
    if (texture.isValid()) {
        painter.drawImage(texture, bounds, tint);
    }
}

void ContractPainter::pushClip(math::Rect2D bounds, float radius) noexcept {
    painter.pushClip(bounds, radius);
    ++clips;
}

void ContractPainter::popClip() {
    if (clips == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The painter of the UI has no clip to end. Call \"popClip\" once for each \"pushClip\".");
    }

    painter.popClip();
    --clips;
}

ContractPainter::~ContractPainter() {
    for (; clips > 0; --clips) {
        painter.popClip();
    }
}

} // namespace haylen::ui
