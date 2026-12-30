#include "ui/ContractPainter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/Surfaces.hpp"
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
    painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = math::Rect2D::fromCenter(center, {radius * 2.0F, radius * 2.0F}), .color = color});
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

void ContractPainter::drawBox(std::string_view part, math::Rect2D bounds) {
    Surfaces::drawBox(painter, context, bounds, findPart(part));
}

math::Color ContractPainter::getTextColor(std::string_view part) {
    return findPart(part).textColor.value_or(context.getColor(Theme::Color::Text));
}

math::Color ContractPainter::getStyleColor(std::string_view part, std::string_view property) {
    return findProperty(part, property, true).color;
}

float ContractPainter::getStyleNumber(std::string_view part, std::string_view property) {
    return findProperty(part, property, false).number;
}

void ContractPainter::drawParagraph(math::Rect2D bounds, std::string_view text, PainterClient::FontRole font, math::Color color, PainterClient::TextAlignment align) {
    Typography::drawParagraph(painter, context, core::ContractEnums::convert<Theme::Font>(font, "font role"), bounds, color, text, core::ContractEnums::convert<Alignment>(align, "text alignment"));
}

PainterClient::Font ContractPainter::getFont(PainterClient::FontRole font) {
    const auto role = core::ContractEnums::convert<Theme::Font>(font, "font role");
    return {.family = context.getFontName(role), .size = context.getFontSize(role), .bold = context.isFontBold(role), .italic = context.isFontItalic(role)};
}

void ContractPainter::drawList(HaylenHandle list, math::Vec2 origin) {
    painter.drawList(context.getDrawList(list), origin);
}

// An empty name is the node itself, and any other name is a part of its kind, at its place among the parts of the kind.
const ResolvedStyle::Part& ContractPainter::findPart(std::string_view part) const {
    if (node == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The painter of a layer of the UI has no style, which only the painter of a kind of node reads.");
    }

    const ResolvedStyle& style = node->getStyle();
    if (part.empty()) {
        return style.getNode();
    }

    const std::span<const std::string> parts = node->getKindDescriptor().getParts();
    const auto found = std::ranges::find(parts, part);
    if (found == parts.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component kind \"{}\" has no part \"{}\". Declare it in the \"parts\" of the kind.", node->getKind(), part));
    }

    return style.getPart(static_cast<std::size_t>(found - parts.begin()));
}

const StyleProperty::Resolved& ContractPainter::findProperty(std::string_view part, std::string_view property, bool color) const {
    const ResolvedStyle::Part& resolved = findPart(part);
    const KindDescriptor& kind = node->getKindDescriptor();
    const std::optional<std::size_t> index = kind.findStyleProperty(property);
    if (!index || kind.getStyleProperties()[*index].isColor() != color) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component kind \"{}\" has no style property \"{}\" that holds {}. Declare it in the \"styleProperties\" of the kind.", node->getKind(), property, color ? "a color" : "a number"));
    }

    return resolved.properties.at(*index);
}

ContractPainter::~ContractPainter() {
    for (; clips > 0; --clips) {
        painter.popClip();
    }
}

} // namespace haylen::ui
