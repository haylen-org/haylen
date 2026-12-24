#include "haylen/ui/paint/PaintList.hpp"

#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void PaintList::add(Drawing drawing) {
    if (std::holds_alternative<Clip>(drawing)) {
        ++openClips;
    } else if (std::holds_alternative<Unclip>(drawing)) {
        if (openClips == 0) {
            throw std::invalid_argument("A paint list ends a clip with \"unclip\" only after a \"clip\" that it ends.");
        }

        --openClips;
    }

    drawings.push_back(std::move(drawing));
}

// Each drawing moves to the content of the node, and the clips that the list left open end with it, so they never reach the paint of another node.
void PaintList::play(PaintContext& paintContext, Painter& painter, const ResolvedStyle& style) const {
    Context& context = paintContext.getContext();
    const math::Vec2 origin = paintContext.getContent().getPosition();
    std::size_t clips = 0;
    for (const Drawing& drawing : drawings) {
        if (const auto* shape = std::get_if<graphics2d::Shape2D>(&drawing)) {
            graphics2d::Shape2D moved = *shape;
            moved.bounds = shape->bounds.translated(origin);
            painter.drawShape(moved);
        } else if (const auto* text = std::get_if<Text>(&drawing)) {
            const std::optional<math::Color> partColor = text->part ? style.getPart(*text->part).textColor : std::nullopt;
            const math::Color color = text->color.value_or(partColor.value_or(context.getColor(Theme::Color::Text)));
            Typography::drawParagraph(painter, context, text->font, text->bounds.translated(origin), color, text->text, text->align);
        } else if (const auto* image = std::get_if<Image>(&drawing)) {
            const math::Rect2D area = image->bounds.translated(origin);
            painter.drawImage(context.getImage(image->image, area.getSize()), area, image->tint, {}, image->radius);
        } else if (const auto* line = std::get_if<Line>(&drawing)) {
            painter.drawPolyline(place(line->points, origin), {.width = line->width, .color = line->color, .closed = line->closed});
        } else if (const auto* polygon = std::get_if<Polygon>(&drawing)) {
            painter.drawPolygon(place(polygon->points, origin), polygon->color);
        } else if (const auto* box = std::get_if<Box>(&drawing)) {
            Surfaces::drawBox(painter, context, box->bounds.translated(origin), style.getPart(box->part));
        } else if (const auto* clip = std::get_if<Clip>(&drawing)) {
            painter.pushClip(clip->bounds.translated(origin), clip->radius);
            ++clips;
        } else {
            painter.popClip();
            --clips;
        }
    }

    for (; clips > 0; --clips) {
        painter.popClip();
    }
}

std::span<const math::Vec2> PaintList::place(const std::vector<math::Vec2>& points, math::Vec2 origin) const {
    placed.clear();
    for (const math::Vec2 point : points) {
        placed.push_back(point + origin);
    }

    return placed;
}

} // namespace haylen::ui
