#include "haylen/2d/graphics/Box2D.hpp"

#include <algorithm>

namespace haylen::graphics2d {

void Box2D::setRadius(float value) noexcept {
    for (Corner& corner : corners) {
        corner.radius = {value, value};
    }
}

void Box2D::setBorder(float width, math::Color color) noexcept {
    for (Side& side : border.sides) {
        side = {.width = width, .color = color};
    }
}

std::optional<Box2D::CornerShape> Box2D::cornerShapeFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kCornerShapeNames, name, &std::pair<std::string_view, CornerShape>::first);
    return found != kCornerShapeNames.end() ? std::optional<CornerShape>(found->second) : std::nullopt;
}

std::string_view Box2D::cornerShapeName(CornerShape value) noexcept {
    const auto found = std::ranges::find(kCornerShapeNames, value, &std::pair<std::string_view, CornerShape>::second);
    return found != kCornerShapeNames.end() ? found->first : std::string_view{};
}

std::optional<Box2D::BorderStyle> Box2D::borderStyleFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kBorderStyleNames, name, &std::pair<std::string_view, BorderStyle>::first);
    return found != kBorderStyleNames.end() ? std::optional<BorderStyle>(found->second) : std::nullopt;
}

std::string_view Box2D::borderStyleName(BorderStyle value) noexcept {
    const auto found = std::ranges::find(kBorderStyleNames, value, &std::pair<std::string_view, BorderStyle>::second);
    return found != kBorderStyleNames.end() ? found->first : std::string_view{};
}

std::optional<Box2D::BorderAlign> Box2D::borderAlignFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kBorderAlignNames, name, &std::pair<std::string_view, BorderAlign>::first);
    return found != kBorderAlignNames.end() ? std::optional<BorderAlign>(found->second) : std::nullopt;
}

std::string_view Box2D::borderAlignName(BorderAlign value) noexcept {
    const auto found = std::ranges::find(kBorderAlignNames, value, &std::pair<std::string_view, BorderAlign>::second);
    return found != kBorderAlignNames.end() ? found->first : std::string_view{};
}

} // namespace haylen::graphics2d
