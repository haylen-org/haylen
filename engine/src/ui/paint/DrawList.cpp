#include "haylen/ui/paint/DrawList.hpp"

#include <algorithm>

#include "haylen/text/RichText.hpp"

namespace haylen::ui {

std::size_t DrawList::findChildren() const noexcept {
    const std::span<const Command> recorded = getCommands();
    const auto found = std::ranges::find_if(recorded, [](const Command& command) { return std::holds_alternative<Children>(command); });
    return static_cast<std::size_t>(found - recorded.begin());
}

bool DrawList::hasLayer(PaintLayer layer) const noexcept {
    for (const Command& command : getCommands()) {
        const Layer* placed = std::get_if<Layer>(&command);
        if (placed != nullptr && placed->layer == layer) {
            return true;
        }
    }

    return false;
}

math::Rect2D DrawList::getBounds() const {
    math::Rect2D bounds;
    bool found = false;
    for (const Command& command : getCommands()) {
        const std::optional<math::Rect2D> painted = getPainted(command);
        if (!painted || painted->isEmpty()) {
            continue;
        }

        bounds = found ? bounds.merged(*painted) : *painted;
        found = true;
    }

    return bounds;
}

std::optional<math::Rect2D> DrawList::getPainted(const Command& command) {
    if (const auto* shape = std::get_if<Shape>(&command)) {
        return shape->shape.bounds;
    }
    if (const auto* glass = std::get_if<Glass>(&command)) {
        return glass->shape.bounds;
    }
    if (const auto* box = std::get_if<Box>(&command)) {
        return getPainted(*box);
    }
    if (const auto* polygon = std::get_if<Polygon>(&command)) {
        return getPainted(polygon->points, 0.0F);
    }
    if (const auto* line = std::get_if<Polyline>(&command)) {
        return getPainted(line->points, line->width * 0.5F);
    }
    if (const auto* text = std::get_if<Text>(&command)) {
        return text->layout ? std::optional(math::Rect2D(text->position.x, text->position.y, text->layout->size.x, text->layout->size.y)) : std::nullopt;
    }
    if (const auto* rich = std::get_if<RichText>(&command)) {
        const math::Vec2 size = rich->richText ? rich->richText->getSize() * rich->scale : math::Vec2{};
        return math::Rect2D(rich->position.x, rich->position.y, size.x, size.y);
    }
    if (const auto* slice = std::get_if<NineSlice>(&command)) {
        return slice->area;
    }
    if (const auto* image = std::get_if<Image>(&command)) {
        return image->area;
    }

    return std::nullopt;
}

math::Rect2D DrawList::getPainted(const Box& box) {
    math::Rect2D painted = box.rect;
    for (const graphics2d::Box2D::Shadow& shadow : box.box.shadows) {
        if (!shadow.inset) {
            const math::Rect2D cast = box.rect.expanded(shadow.blur + shadow.spread);
            painted = painted.merged({cast.x + shadow.offset.x, cast.y + shadow.offset.y, cast.width, cast.height});
        }
    }

    if (box.box.outline.width > 0.0F) {
        painted = painted.merged(box.rect.expanded(box.box.outline.offset + box.box.outline.width));
    }

    return painted;
}

std::optional<math::Rect2D> DrawList::getPainted(std::span<const math::Vec2> points, float reach) {
    if (points.empty()) {
        return std::nullopt;
    }

    math::Vec2 low = points.front();
    math::Vec2 high = points.front();
    for (const math::Vec2 point : points) {
        low = math::Vec2::min(low, point);
        high = math::Vec2::max(high, point);
    }

    return math::Rect2D::fromMinMax(low, high).expanded(reach);
}

} // namespace haylen::ui
