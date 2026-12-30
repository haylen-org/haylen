#include "haylen/ui/paint/DrawListPlayer.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>

#include "haylen/2d/graphics/Renderer2D.hpp"

namespace haylen::ui {

std::size_t DrawListPlayer::add(const Segment& segment) {
    segments.push_back(segment);
    return segments.size() - 1;
}

math::Rect2D DrawListPlayer::mapClip(const Segment& segment, const math::Rect2D& clip) noexcept {
    return transformRect(segment.clipMap, clip);
}

math::Rect2D DrawListPlayer::getPainted(const Segment& segment) {
    math::Rect2D painted = segment.list->getBounds();
    for (const DrawList& layer : segment.layers) {
        const math::Rect2D bounds = layer.getBounds();
        if (!bounds.isEmpty()) {
            painted = painted.isEmpty() ? bounds : painted.merged(bounds);
        }
    }

    return painted.isEmpty() ? painted : transformRect(segment.transform, painted);
}

math::Rect2D DrawListPlayer::transformRect(const math::Transform2D& transform, const math::Rect2D& rect) noexcept {
    const math::Vec2 first = transform.apply(rect.getMin());
    const math::Vec2 second = transform.apply(rect.getMax());
    return math::Rect2D::fromMinMax(math::Vec2::min(first, second), math::Vec2::max(first, second));
}

// A mirror across an axis swaps the edges that lie across it.
graphics2d::Renderer2D::Fade DrawListPlayer::transformFade(const math::Transform2D& transform, const graphics2d::Renderer2D::Fade& fade) noexcept {
    graphics2d::Renderer2D::Fade placed = fade;
    placed.length = fade.length * getMagnitude(transform);
    if (transform.a < 0.0F) {
        std::swap(placed.left, placed.right);
    }

    if (transform.d < 0.0F) {
        std::swap(placed.top, placed.bottom);
    }

    return placed;
}

DrawListPlayer::Range DrawListPlayer::getRange(const Segment& segment) noexcept {
    const std::size_t size = segment.list->size();
    const std::size_t children = segment.list->findChildren();
    switch (segment.part) {
    case Part::Whole:
        return {.first = 0, .end = size};
    case Part::BeforeChildren:
        return {.first = 0, .end = children};
    case Part::AfterChildren:
        return {.first = std::min(children + 1, size), .end = size};
    }

    return {};
}

bool DrawListPlayer::drawsLayersBefore(const Segment& segment) noexcept {
    return segment.part != Part::AfterChildren && !segment.layers.empty();
}

void DrawListPlayer::play(graphics2d::Renderer2D& renderer, const Segment& segment, const math::Rect2D& clip) const {
    Replay replay{.renderer = renderer, .segment = segment, .clip = clip};
    begin(replay);

    const bool layersBefore = drawsLayersBefore(segment);
    if (layersBefore && !segment.list->hasLayer(PaintLayer::Highlight)) {
        playLayer(replay, PaintLayer::Highlight);
    }

    playCommands(replay, *segment.list, getRange(segment));

    // The layers the list does not place draw over what the node paints and under its children.
    if (layersBefore) {
        for (const PaintLayer layer : {PaintLayer::Selection, PaintLayer::Caret, PaintLayer::Focus}) {
            if (!segment.list->hasLayer(layer)) {
                playLayer(replay, layer);
            }
        }
    }

    end(replay);
}

void DrawListPlayer::begin(Replay& replay) {
    replay.renderer.pushClip(replay.clip);
    replay.renderer.pushTransform(replay.segment.transform);
    replay.renderer.pushTint(replay.segment.tint);
}

void DrawListPlayer::end(Replay& replay) {
    replay.renderer.popTint();
    replay.renderer.popTransform();
    replay.renderer.popClip();
}

// The renderer replays the draws between the marks in one call each, and the player acts on each mark.
void DrawListPlayer::playCommands(Replay& replay, const DrawList& list, Range range) {
    const graphics2d::DrawList2D& draws = list.getDraws();
    const std::span<const graphics2d::DrawList2D::Command> commands = draws.getCommands();
    std::size_t first = range.first;
    for (std::size_t index = range.first; index < range.end; ++index) {
        const auto* mark = std::get_if<graphics2d::DrawList2D::Mark>(&commands[index]);
        if (mark == nullptr) {
            continue;
        }

        replay.renderer.drawList(draws, first, index);
        playMark(replay, list, *mark);
        first = index + 1;
    }

    replay.renderer.drawList(draws, first, range.end);
}

void DrawListPlayer::playLayer(Replay& replay, PaintLayer layer) {
    const auto index = static_cast<std::size_t>(layer);
    if (index < replay.segment.layers.size()) {
        const DrawList& list = replay.segment.layers[index];
        playCommands(replay, list, {.first = 0, .end = list.size()});
    }
}

// A clip that replaces the clips around it leaves the clip of the place of the segment, which the list opens only while no clip of its own is open, and the clip of the place comes back once it closes.
void DrawListPlayer::playMark(Replay& replay, const DrawList& list, const graphics2d::DrawList2D::Mark& mark) {
    graphics2d::Renderer2D& renderer = replay.renderer;
    if (mark.value == DrawList::kReplaceClip) {
        end(replay);
        renderer.pushTransform(replay.segment.transform);
        renderer.pushTint(replay.segment.tint);
        return;
    }

    if (mark.value == DrawList::kEndReplaceClip) {
        renderer.popTint();
        renderer.popTransform();
        begin(replay);
        return;
    }

    if (const std::optional<PaintLayer> layer = DrawList::findLayer(mark)) {
        playLayer(replay, *layer);
    } else if (const DrawList::Nested* nested = list.findNested(mark)) {
        playNested(replay, *nested);
    }
}

// The owner may have recorded the list again since the node painted it.
void DrawListPlayer::playNested(Replay& replay, const DrawList::Nested& nested) {
    if (!nested.list->isClosed()) {
        throw std::logic_error("A draw list that a node of the UI shows left a clip, a fade or a filter open. End each one with \"popClip\", \"popFade\" or \"popFilter\" before the frame draws.");
    }

    replay.renderer.pushTransform(math::Transform2D::translation(nested.origin));
    replay.renderer.pushTint(nested.tint);
    replay.renderer.drawList(*nested.list);
    replay.renderer.popTint();
    replay.renderer.popTransform();
}

void DrawListPlayer::take(std::size_t index) {
    takenOrder.push_back(index);
}

DrawListPlayer::Drawn DrawListPlayer::inspect() const {
    Drawn drawn;
    std::vector<bool> inspected(segments.size(), false);
    for (const std::size_t index : takenOrder) {
        if (!inspected.at(index)) {
            inspected[index] = true;
            collectSegment(segments[index], drawn);
        }
    }

    for (std::size_t index = 0; index < segments.size(); ++index) {
        if (!inspected[index]) {
            collectSegment(segments[index], drawn);
        }
    }

    return drawn;
}

void DrawListPlayer::collectSegment(const Segment& segment, Drawn& drawn) {
    drawn.clips.push_back(mapClip(segment, segment.placeClip));
    if (drawsLayersBefore(segment) && !segment.list->hasLayer(PaintLayer::Highlight)) {
        collect(segment, segment.layers[static_cast<std::size_t>(PaintLayer::Highlight)], drawn);
    }

    collect(segment, *segment.list, getRange(segment), drawn);

    if (!drawsLayersBefore(segment)) {
        return;
    }

    for (const PaintLayer layer : {PaintLayer::Selection, PaintLayer::Caret, PaintLayer::Focus}) {
        if (!segment.list->hasLayer(layer)) {
            collect(segment, segment.layers[static_cast<std::size_t>(layer)], drawn);
        }
    }
}

void DrawListPlayer::collect(const Segment& segment, const DrawList& list, Drawn& drawn) {
    collect(segment, list, {.first = 0, .end = list.size()}, drawn);
}

void DrawListPlayer::collect(const Segment& segment, const DrawList& list, Range range, Drawn& drawn) {
    const std::span<const graphics2d::DrawList2D::Command> commands = list.getDraws().getCommands();
    for (const graphics2d::DrawList2D::Command& command : commands.subspan(range.first, range.end - range.first)) {
        if (const auto* mark = std::get_if<graphics2d::DrawList2D::Mark>(&command)) {
            collectMark(segment, list, *mark, drawn);
        } else {
            collectDraw(segment, command, drawn);
        }
    }
}

void DrawListPlayer::collectMark(const Segment& segment, const DrawList& list, const graphics2d::DrawList2D::Mark& mark, Drawn& drawn) {
    const std::optional<PaintLayer> layer = DrawList::findLayer(mark);
    if (layer && static_cast<std::size_t>(*layer) < segment.layers.size()) {
        collect(segment, segment.layers[static_cast<std::size_t>(*layer)], drawn);
        return;
    }

    if (const DrawList::Nested* nested = list.findNested(mark)) {
        Segment placed = segment;
        placed.transform = segment.transform * math::Transform2D::translation(nested->origin);
        placed.tint = segment.tint * nested->tint;
        for (const graphics2d::DrawList2D::Command& command : nested->list->getCommands()) {
            collectDraw(placed, command, drawn);
        }
    }
}

void DrawListPlayer::collectDraw(const Segment& segment, const graphics2d::DrawList2D::Command& command, Drawn& drawn) {
    if (const auto* shape = std::get_if<graphics2d::DrawList2D::Shape>(&command)) {
        drawn.shapes.push_back(transformShape(segment, shape->shape));
    } else if (const auto* glass = std::get_if<graphics2d::DrawList2D::Glass>(&command)) {
        drawn.shapes.push_back(transformShape(segment, glass->shape));
    } else if (const auto* box = std::get_if<graphics2d::DrawList2D::Box>(&command)) {
        drawn.boxes.push_back(*box);
    } else if (const auto* polygon = std::get_if<graphics2d::DrawList2D::Polygon>(&command)) {
        graphics2d::DrawList2D::Polygon& placed = drawn.polygons.emplace_back(*polygon);
        for (math::Vec2& point : placed.points) {
            point = segment.transform.apply(point);
        }

        placed.color = polygon->color * segment.tint;
    } else if (const auto* line = std::get_if<graphics2d::DrawList2D::Polyline>(&command)) {
        graphics2d::DrawList2D::Polyline& placed = drawn.polylines.emplace_back(*line);
        for (math::Vec2& point : placed.points) {
            point = segment.transform.apply(point);
        }

        placed.width = line->width * getMagnitude(segment.transform);
        placed.color = line->color * segment.tint;
    } else if (const auto* text = std::get_if<graphics2d::DrawList2D::Text>(&command)) {
        text::Style style = text->style;
        style.size *= getMagnitude(segment.transform);
        style.color = style.color * segment.tint;
        DrawnText& placed = drawn.texts.emplace_back(DrawnText{.family = text->family, .content = text->content, .origin = segment.transform.apply(text->position), .style = style, .colors = text->colors, .axes = {std::copysign(1.0F, segment.transform.a), std::copysign(1.0F, segment.transform.d)}});
        for (text::ColorRun& run : placed.colors) {
            run.color = run.color * segment.tint;
        }
    } else if (const auto* image = std::get_if<graphics2d::DrawList2D::Image>(&command)) {
        drawn.images.push_back({.texture = image->texture, .area = transformRect(segment.transform, image->area), .source = image->source, .tint = image->tint * segment.tint});
    } else if (const auto* slice = std::get_if<graphics2d::DrawList2D::NineSlice>(&command)) {
        drawn.nineSlices.push_back({.slice = slice->slice, .area = transformRect(segment.transform, slice->area), .color = slice->color * segment.tint, .borderScale = slice->borderScale});
    } else if (const auto* clip = std::get_if<graphics2d::DrawList2D::PushClip>(&command)) {
        drawn.clips.push_back(transformRect(segment.transform, clip->rect));
    } else if (const auto* fade = std::get_if<graphics2d::DrawList2D::PushFade>(&command)) {
        drawn.fades.push_back({.area = transformRect(segment.transform, fade->rect), .edges = transformFade(segment.transform, fade->fade)});
    } else if (const auto* filter = std::get_if<graphics2d::DrawList2D::PushFilter>(&command)) {
        drawn.filters.push_back(filter->colors);
    }
}

// The radii run from the top left corner clockwise, so a mirror across the vertical axis swaps the corners of each side and a mirror across the horizontal axis swaps the corners of the top and the bottom.
graphics2d::Shape2D DrawListPlayer::transformShape(const Segment& segment, const graphics2d::Shape2D& shape) noexcept {
    const math::Transform2D& transform = segment.transform;
    const float magnitude = getMagnitude(transform);
    graphics2d::Shape2D placed = shape;
    placed.bounds = transformRect(transform, shape.bounds);
    for (std::size_t corner = 0; corner < placed.radii.size(); ++corner) {
        const std::size_t across = transform.a < 0.0F ? corner ^ 1U : corner;
        const std::size_t source = transform.d < 0.0F ? 3U - across : across;
        placed.radii[corner] = shape.radii[source] * magnitude;
    }

    placed.borderWidth *= magnitude;
    placed.softness *= magnitude;
    placed.color = placed.color * segment.tint;
    placed.borderColor = placed.borderColor * segment.tint;
    return placed;
}

float DrawListPlayer::getMagnitude(const math::Transform2D& transform) noexcept {
    return std::min(std::fabs(transform.a), std::fabs(transform.d));
}

} // namespace haylen::ui
