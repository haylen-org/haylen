#include "haylen/ui/paint/DrawListPlayer.hpp"

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <utility>
#include <variant>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Sprite.hpp"

namespace haylen::ui {

std::size_t DrawListPlayer::add(const Segment& segment) {
    segments.push_back(segment);
    return segments.size() - 1;
}

math::Rect2D DrawListPlayer::mapClip(const Segment& segment, const math::Rect2D& clip) noexcept {
    return transformRect(segment.clipMap, clip);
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

void DrawListPlayer::playCommands(Replay& replay, const DrawList& list, Range range) {
    const std::span<const DrawList::Command> commands = list.getCommands();
    for (std::size_t index = range.first; index < range.end; ++index) {
        playCommand(replay, commands[index]);
    }
}

void DrawListPlayer::playLayer(Replay& replay, PaintLayer layer) {
    const auto index = static_cast<std::size_t>(layer);
    if (index < replay.segment.layers.size()) {
        const DrawList& list = replay.segment.layers[index];
        playCommands(replay, list, {.first = 0, .end = list.size()});
    }
}

void DrawListPlayer::playCommand(Replay& replay, const DrawList::Command& command) {
    graphics2d::Renderer2D& renderer = replay.renderer;
    // clang-format off
    std::visit([&replay, &renderer](const auto& drawn) {
        using Kind = std::decay_t<decltype(drawn)>;
        if constexpr (std::is_same_v<Kind, DrawList::Shape>) {
            renderer.drawShape(drawn.shape, {.blend = drawn.blend});
        } else if constexpr (std::is_same_v<Kind, DrawList::Glass>) {
            renderer.drawGlass(drawn.shape, drawn.glass);
        } else if constexpr (std::is_same_v<Kind, DrawList::Box>) {
            renderer.drawBox(drawn.rect, drawn.box);
        } else if constexpr (std::is_same_v<Kind, DrawList::Polygon>) {
            renderer.drawPolygon(drawn.points, drawn.color);
        } else if constexpr (std::is_same_v<Kind, DrawList::Polyline>) {
            renderer.drawStroke(drawn.points, {.width = drawn.width, .color = drawn.color, .join = drawn.join, .cap = drawn.cap, .closed = drawn.closed});
        } else if constexpr (std::is_same_v<Kind, DrawList::Text>) {
            renderer.drawText(*drawn.layout, drawn.position, drawn.style, drawn.colors);
        } else if constexpr (std::is_same_v<Kind, DrawList::RichText>) {
            renderer.drawRichText(*drawn.richText, drawn.position, {}, drawn.scale, drawn.tint);
        } else if constexpr (std::is_same_v<Kind, DrawList::NineSlice>) {
            renderer.drawNineSlice(drawn.slice, drawn.area, drawn.color, {}, drawn.borderScale);
        } else if constexpr (std::is_same_v<Kind, DrawList::Image>) {
            playImage(renderer, drawn);
        } else if constexpr (std::is_same_v<Kind, DrawList::PushClip>) {
            playPushClip(replay, drawn);
        } else if constexpr (std::is_same_v<Kind, DrawList::PopClip>) {
            playPopClip(replay);
        } else if constexpr (std::is_same_v<Kind, DrawList::PushFade>) {
            renderer.pushFade(drawn.rect, drawn.fade);
        } else if constexpr (std::is_same_v<Kind, DrawList::PopFade>) {
            renderer.popFade();
        } else if constexpr (std::is_same_v<Kind, DrawList::PushFilter>) {
            renderer.beginGroup({.filter = {.colors = drawn.colors}});
        } else if constexpr (std::is_same_v<Kind, DrawList::PopFilter>) {
            renderer.endGroup();
        } else if constexpr (std::is_same_v<Kind, DrawList::Layer>) {
            playLayer(replay, drawn.layer);
        }
    }, command);
    // clang-format on
}

// A clip that replaces the clips around it leaves the clip of the place of the segment, which the list opens only while no clip of its own is open, and the clip of the place comes back once it closes.
void DrawListPlayer::playPushClip(Replay& replay, const DrawList::PushClip& clip) {
    graphics2d::Renderer2D& renderer = replay.renderer;
    if (clip.replace) {
        end(replay);
        renderer.pushTransform(replay.segment.transform);
        renderer.pushClip(clip.rect, clip.radius);
        renderer.pushTint(replay.segment.tint);
        replay.replaced = true;
    } else {
        renderer.pushClip(clip.rect, clip.radius);
    }

    ++replay.clipDepth;
}

void DrawListPlayer::playPopClip(Replay& replay) {
    graphics2d::Renderer2D& renderer = replay.renderer;
    --replay.clipDepth;
    if (!replay.replaced || replay.clipDepth > 0) {
        renderer.popClip();
        return;
    }

    renderer.popTint();
    renderer.popClip();
    renderer.popTransform();
    replay.replaced = false;
    begin(replay);
}

// An image draws as the quad of its area with the texture coordinates of its source, without the fade of the edges of a mesh, so its edges stay where the pixels of the texture end.
void DrawListPlayer::playImage(graphics2d::Renderer2D& renderer, const DrawList::Image& image) {
    const math::Vec2 size = image.texture.getSize();
    if (size.x <= 0.0F || size.y <= 0.0F) {
        return;
    }

    renderer.draw(graphics2d::Sprite{.texture = image.texture, .source = image.source, .position = image.area.getMin(), .size = image.area.getSize(), .pivot = {}, .color = image.tint});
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
    const std::span<const DrawList::Command> commands = list.getCommands();
    for (std::size_t index = range.first; index < range.end; ++index) {
        const DrawList::Command& command = commands[index];
        if (const auto* shape = std::get_if<DrawList::Shape>(&command)) {
            drawn.shapes.push_back(transformShape(segment, shape->shape));
        } else if (const auto* glass = std::get_if<DrawList::Glass>(&command)) {
            drawn.shapes.push_back(transformShape(segment, glass->shape));
        } else if (const auto* line = std::get_if<DrawList::Polyline>(&command)) {
            DrawList::Polyline& placed = drawn.polylines.emplace_back(*line);
            for (math::Vec2& point : placed.points) {
                point = segment.transform.apply(point);
            }

            placed.width = line->width * getMagnitude(segment.transform);
            placed.color = line->color * segment.tint;
        } else if (const auto* text = std::get_if<DrawList::Text>(&command)) {
            text::Style style = text->style;
            style.size *= getMagnitude(segment.transform);
            style.color = style.color * segment.tint;
            DrawnText& placed = drawn.texts.emplace_back(DrawnText{.family = text->family, .content = text->content, .origin = segment.transform.apply(text->position), .style = style, .colors = text->colors, .axes = {std::copysign(1.0F, segment.transform.a), std::copysign(1.0F, segment.transform.d)}});
            for (text::ColorRun& run : placed.colors) {
                run.color = run.color * segment.tint;
            }
        } else if (const auto* image = std::get_if<DrawList::Image>(&command)) {
            drawn.images.push_back({.texture = image->texture, .area = transformRect(segment.transform, image->area), .source = image->source, .tint = image->tint * segment.tint});
        } else if (const auto* slice = std::get_if<DrawList::NineSlice>(&command)) {
            drawn.nineSlices.push_back({.slice = slice->slice, .area = transformRect(segment.transform, slice->area), .color = slice->color * segment.tint, .borderScale = slice->borderScale});
        } else if (const auto* clip = std::get_if<DrawList::PushClip>(&command)) {
            drawn.clips.push_back(transformRect(segment.transform, clip->rect));
        } else if (const auto* fade = std::get_if<DrawList::PushFade>(&command)) {
            drawn.fades.push_back({.area = transformRect(segment.transform, fade->rect), .edges = transformFade(segment.transform, fade->fade)});
        } else if (const auto* filter = std::get_if<DrawList::PushFilter>(&command)) {
            drawn.filters.push_back(filter->colors);
        } else if (const auto* layer = std::get_if<DrawList::Layer>(&command)) {
            const auto slot = static_cast<std::size_t>(layer->layer);
            if (slot < segment.layers.size()) {
                collect(segment, segment.layers[slot], drawn);
            }
        }
    }
}

// The radii run from the top left corner clockwise, so a mirror across the vertical axis swaps the corners of each side and a mirror across the horizontal axis swaps the corners of the top and the bottom.
graphics2d::Shape DrawListPlayer::transformShape(const Segment& segment, const graphics2d::Shape& shape) noexcept {
    const math::Transform2D& transform = segment.transform;
    const float magnitude = getMagnitude(transform);
    graphics2d::Shape placed = shape;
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
