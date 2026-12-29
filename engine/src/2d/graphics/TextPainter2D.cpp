#include "2d/graphics/TextPainter2D.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "2d/graphics/FrameStorage2D.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/text/Font.hpp"

namespace haylen::graphics2d {

TextPainter2D::TextPainter2D(graphics::Texture whiteTexture, VectorAtlas2D& vectorAtlas) : white(std::move(whiteTexture)), vectors(vectorAtlas) {}

float TextPainter2D::PixelGrid::snapX(float x) const noexcept {
    return (std::round(x * scale.x + offset.x) - offset.x) / scale.x;
}

float TextPainter2D::PixelGrid::snapY(float y) const noexcept {
    return (std::round(y * scale.y + offset.y) - offset.y) / scale.y;
}

void TextPainter2D::clear() noexcept {
    for (std::size_t index = 0; index < batchCount; ++index) {
        batches[index].texture = {};
        batches[index].instances.clear();
    }

    batchCount = 0;
    layerStart = 0;
    currentLine = nullptr;
    lineShift = {};
}

// A glyph that fills its shape alone draws with the program of plain glyphs, which skips the work of outlines, synthetic bold and softness.
// The first glyph of a layer goes on with the last batch of the layer under it where it can. The glyphs of a layer that lie on several pages, or in several fonts, join the batch of their page while the program stays the same, so a paragraph whose glyphs change between them costs a draw for each page and not one for each change.
TextPainter2D::Batch& TextPainter2D::add(Program2D requested, const graphics::Texture& texture, const GpuInstance2D& instance) {
    const Program2D program = requested == Program2D::Text && instance.isPlainGlyph() ? Program2D::PlainText : requested;
    if (layerStart == batchCount && batchCount > 0) {
        --layerStart;
    }

    for (std::size_t index = batchCount; index > layerStart && batches[index - 1].program == program; --index) {
        if (batches[index - 1].texture == texture) {
            FrameStorage2D::append(batches[index - 1].instances, instance);
            return batches[index - 1];
        }
    }

    if (batchCount == batches.size()) {
        FrameStorage2D::append(batches, {});
    }

    Batch& next = batches[batchCount++];
    next.program = program;
    next.texture = texture;
    next.instances.clear();
    FrameStorage2D::append(next.instances, instance);
    return next;
}

GpuInstance2D TextPainter2D::makeGlyph(const text::Font::Place& at, SpriteInstance2D instance, const GpuInstance2D::TextParameters& parameters) {
    instance.source = at.source;
    return GpuInstance2D::makeGlyph(*at.page->getResource(), instance, parameters);
}

// The pivot lies inside the quad, so no corner of a turned quad lies further from it than the diagonal and the lean of the quad.
bool TextPainter2D::isShown(const SpriteInstance2D& quad, float skew) const noexcept {
    if (!target.shown) {
        return true;
    }

    const float lean = std::fabs(skew * quad.size.y);
    if (quad.rotation != 0.0F) {
        const float reach = quad.size.getLength() + lean;
        return target.shown->intersects(math::Rect2D::fromCenter(quad.position, {reach * 2.0F, reach * 2.0F}));
    }

    const math::Vec2 first = quad.position - quad.size * quad.pivot;
    const math::Vec2 second = first + quad.size;
    const math::Vec2 low = math::Vec2::min(first, second);
    const math::Vec2 high = math::Vec2::max(first, second);
    return target.shown->intersects(math::Rect2D::fromMinMax({low.x - lean, low.y}, {high.x + lean, high.y}));
}

// A glyph that the clip hides asks its font for no place, so it brings no page of the font back.
void TextPainter2D::addGlyph(Program2D program, text::Font& font, const text::Layout::Glyph& glyph, const SpriteInstance2D& placed, const GpuInstance2D::TextParameters& parameters) {
    if (!isShown(placed, parameters.skew)) {
        return;
    }

    const text::Font::Place at = font.place(glyph);
    if (at.page != nullptr) {
        add(program, *at.page, makeGlyph(at, placed, parameters));
    }
}

// A glyph with a gradient takes the record of its gradient right after its own.
void TextPainter2D::addGradientGlyph(text::Font& font, const text::Layout& layout, const text::Layout::Glyph& glyph, const SpriteInstance2D& placed, const GpuInstance2D::TextParameters& parameters, const text::Gradient& gradient) {
    if (!isShown(placed, parameters.skew)) {
        return;
    }

    const text::Font::Place at = font.place(glyph);
    if (at.page != nullptr) {
        Batch& batch = add(Program2D::GradientText, *at.page, makeGlyph(at, placed, parameters));
        FrameStorage2D::append(batch.instances, makeGradient(layout, glyph, gradient));
    }
}

void TextPainter2D::addBox(const SpriteInstance2D& placed) {
    if (isShown(placed, 0.0F)) {
        add(Program2D::Sprite, white, GpuInstance2D::make(*white.getResource(), placed));
    }
}

// A gradient runs across the box of the line of the glyph, or across the block for a glyph outside every line, and reaches 0 and 1 at the corners furthest along its direction. The position along it is linear in the point of the layout, so it is linear in the point of the canvas too, through the inverse of the scale and the rotation that place the glyph.
GpuInstance2D TextPainter2D::makeGradient(const text::Layout& layout, const text::Layout::Glyph& glyph, const text::Gradient& gradient) const noexcept {
    const Frame frame = getFrame(getMiddle(glyph));
    const text::Gradient::Line line = gradient.getLine(layout.getLineBox(glyph));
    const math::Vec2 slope = line.slope;

    const math::Vec2 unscaled{blockScale.x != 0.0F ? slope.x / blockScale.x : 0.0F, blockScale.y != 0.0F ? slope.y / blockScale.y : 0.0F};
    const float cosine = std::cos(frame.rotation);
    const float sine = std::sin(frame.rotation);
    const math::Vec2 axis{unscaled.x * cosine - unscaled.y * sine, unscaled.x * sine + unscaled.y * cosine};
    const float base = line.base + math::Vec2::dot(frame.local, slope) - math::Vec2::dot(frame.position, axis);
    return GpuInstance2D::makeGradient(gradient, axis, base);
}

// A color glyph draws the raster of its vector image that suits the pixels its quad covers, through the sprite program.
void TextPainter2D::addColorGlyph(const text::Layout::Glyph& glyph, SpriteInstance2D instance) {
    if (!isShown(instance, 0.0F)) {
        return;
    }

    const math::Vec2 natural = glyph.image.getSize();
    const float scale = std::max(std::fabs(instance.size.x) / natural.x, std::fabs(instance.size.y) / natural.y) * target.pixelsPerUnit;
    if (!(scale > 0.0F && std::isfinite(scale))) {
        return;
    }

    const VectorAtlas2D::Raster raster = vectors.find(glyph.image, scale, target.frame);
    instance.source = raster.source;
    add(Program2D::Sprite, raster.texture, GpuInstance2D::make(*raster.texture.getResource(), instance));
}

// Plain text turns as one piece around the position, so every glyph turns around its baseline at a turned place. It draws in layers: shadows, the same glyphs moved by the offset on the screen in the shadow color with the blur as softness, where the shadow of a bitmap or color glyph is its silhouette, then the outlines of every glyph, and the fills over them, so no outline covers a neighboring letter.
void TextPainter2D::paintText(const text::Layout& layout, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors, const Target& canvas, const std::optional<PixelGrid>& grid) {
    clear();
    target = canvas;
    blockPosition = position;
    blockOrigin = layout.size * style.anchor;
    blockScale = style.scale;
    blockRotation = style.rotation;
    blockTint = math::Color::white();
    pixels = style.rotation == 0.0F ? grid : std::nullopt;
    path = nullptr;
    paintPlainLayers(layout, style, colors);
}

void TextPainter2D::paintTextOnPath(const text::Layout& layout, const TextPath2D& line, const text::Style& style, std::span<const text::ColorRun> colors, const Target& canvas) {
    clear();
    target = canvas;
    followPath(layout, line, style.scale);
    blockTint = math::Color::white();
    paintPlainLayers(layout, style, colors);
}

void TextPainter2D::paintPlainLayers(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors) {
    if (style.shadowColor.a > 0.0F) {
        paintPlainGlyphs(layout, style, colors, Layer::Shadow);
    }

    if (style.outlineWidth > 0.0F) {
        paintPlainGlyphs(layout, style, colors, Layer::Outline);
    }

    paintPlainGlyphs(layout, style, colors, Layer::Fill);
    paintBoxes(layout, false, style.color);
}

// A synthetic bold bitmap glyph draws a second copy a native pixel to the right. Only distance field glyphs have outlines, and color glyphs fill with their own colors in the alpha of the text.
void TextPainter2D::paintPlainGlyphs(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, Layer layer) {
    layerStart = batchCount;
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        followLine(layout, glyph.character);
        if (!isOnPath(getMiddle(glyph))) {
            continue;
        }

        const text::Layout::Look& look = layout.looks[glyph.look];
        const bool colored = glyph.image.isValid();
        const bool field = look.font->isDistanceField() && !colored;
        const float outline = look.font->toDistance(style.outlineWidth, look.size);
        if (layer == Layer::Outline && !(field && outline > 0.0F)) {
            continue;
        }

        const math::Vec2 moved = layer == Layer::Shadow ? style.shadowOffset : math::Vec2{};
        if (colored) {
            const bool shadow = layer == Layer::Shadow;
            const math::Color color = shadow ? style.shadowColor : math::Color::white().withAlpha(layout.getColor(glyph, colors, style.color).a);
            SpriteInstance2D instance = placeGlyph(glyph, {}, color, shadow ? color.withAlpha(1.0F) : math::Color::transparent());
            instance.position += moved;
            addColorGlyph(glyph, instance);
            continue;
        }

        math::Color color = layout.getColor(glyph, colors, style.color);
        math::Color flash = math::Color::transparent();
        GpuInstance2D::TextParameters parameters = getParameters(look, glyph);
        if (layer == Layer::Shadow) {
            color = style.shadowColor;
            flash = field ? color.withAlpha(outline > 0.0F ? color.a : 0.0F) : color.withAlpha(1.0F);
            parameters.outline = outline;
            parameters.softness = look.font->toDistance(style.shadowBlur, look.size);
        } else if (layer == Layer::Outline) {
            color = math::Color::transparent();
            flash = style.outlineColor;
            parameters.outline = outline;
        }

        SpriteInstance2D instance = placeGlyph(glyph, {}, color, flash);
        instance.position += moved;
        if (layer == Layer::Fill && field && style.gradient) {
            addGradientGlyph(*look.font, layout, glyph, instance, parameters, *style.gradient);
            continue;
        }

        const Program2D program = field ? Program2D::Text : Program2D::Sprite;
        addGlyph(program, *look.font, glyph, instance, parameters);

        if (look.emboldenOffset > 0.0F) {
            SpriteInstance2D copy = placeGlyph(glyph, {look.emboldenOffset, 0.0F}, color, flash);
            copy.position += moved;
            addGlyph(program, *look.font, glyph, copy, parameters);
        }
    }
}

GpuInstance2D::TextParameters TextPainter2D::getParameters(const text::Layout::Look& look, const text::Layout::Glyph& glyph) noexcept {
    // Half of the field spans its spread, so the share of the field that a texel takes gives the spread back.
    const float share = look.font->toDistance(1.0F, look.font->getNativeSize());
    return {.weight = look.font->toDistance(look.weight, look.size), .width = look.font->toDistance(glyph.size.x, look.size), .skew = look.skew, .spread = share > 0.0F ? 0.5F / share : 0.0F};
}

TextPainter2D::Frame TextPainter2D::getBlockFrame() const noexcept {
    return {.local = blockOrigin, .position = blockPosition, .rotation = blockRotation};
}

// The middle of a piece of the layout sits on the path with the baseline that the path follows, lifted by the distance of the path toward the tops of the glyphs, which lie toward negative y in the layout.
TextPainter2D::Frame TextPainter2D::getFrame(float middle) const noexcept {
    if (path == nullptr) {
        return getBlockFrame();
    }

    const TextPath2D::Frame at = path->getFrame(pathStart + middle * blockScale.x);
    const math::Vec2 down{-at.tangent.y, at.tangent.x};
    return {.local = {middle, pathBaseline}, .position = at.point - down * path->getDistance(), .rotation = std::atan2(at.tangent.y, at.tangent.x)};
}

bool TextPainter2D::isOnPath(float middle) const noexcept {
    if (path == nullptr || path->isClosed()) {
        return true;
    }

    const float along = pathStart + middle * blockScale.x;
    return along >= 0.0F && along <= path->getLength();
}

float TextPainter2D::getMiddle(const text::Layout::Glyph& glyph) noexcept {
    return glyph.position.x + glyph.size.x * 0.5F;
}

math::Vec2 TextPainter2D::place(math::Vec2 local, const Frame& frame) const noexcept {
    const math::Vec2 scaled = (local - frame.local) * blockScale;
    if (frame.rotation == 0.0F) {
        return frame.position + scaled;
    }

    const float cosine = std::cos(frame.rotation);
    const float sine = std::sin(frame.rotation);
    return frame.position + math::Vec2{scaled.x * cosine - scaled.y * sine, scaled.x * sine + scaled.y * cosine};
}

// Every line lands on a pixel column of its own, since a centered or right-aligned line may start half a pixel from the others.
void TextPainter2D::followLine(const text::Layout& layout, std::size_t character) noexcept {
    if (!pixels || (currentLine != nullptr && character >= currentLine->firstCharacter && character < currentLine->endCharacter)) {
        return;
    }

    const auto found = std::ranges::upper_bound(layout.lines, character, {}, &text::Layout::Line::endCharacter);
    currentLine = found != layout.lines.end() ? &*found : nullptr;
    lineBaseline = currentLine != nullptr ? currentLine->baseline : 0.0F;
    const math::Vec2 start = place({currentLine != nullptr ? currentLine->box.x : 0.0F, lineBaseline}, getBlockFrame());
    lineShift = math::Vec2{pixels->snapX(start.x), pixels->snapY(start.y)} - start;
}

math::Vec2 TextPainter2D::getShownSize(math::Vec2 size) const noexcept {
    const float pixel = 1.0F / target.pixelsPerUnit;
    return {std::fabs(size.x) < pixel ? std::copysign(pixel, size.x) : size.x, std::fabs(size.y) < pixel ? std::copysign(pixel, size.y) : size.y};
}

math::Rect2D TextPainter2D::placeBox(const text::Layout& layout, const text::Layout::Box& box) noexcept {
    using Kind = text::Layout::Box::Kind;
    const Frame frame = getBlockFrame();
    const math::Vec2 first = place(box.rect.getMin(), frame);
    const math::Vec2 size = box.rect.getSize() * blockScale;
    if (!pixels) {
        const math::Vec2 shown = getShownSize(size);
        const math::Vec2 start = first - (shown - size) * 0.5F;
        return {start.x, start.y, shown.x, shown.y};
    }

    math::Vec2 shift{};
    if (box.kind == Kind::Underline || box.kind == Kind::Strike || box.kind == Kind::Background) {
        followLine(layout, box.firstCharacter);
        shift = {lineShift.x, box.kind == Kind::Background ? 0.0F : lineShift.y};
    }

    math::Vec2 low = math::Vec2::min(first, first + size) + shift;
    math::Vec2 high = math::Vec2::max(first, first + size) + shift;
    low = {pixels->snapX(low.x), pixels->snapY(low.y)};
    high = {pixels->snapX(high.x), pixels->snapY(high.y)};
    return math::Rect2D::fromMinMax(low, math::Vec2::max(high, low + math::Vec2{1.0F / std::fabs(pixels->scale.x), 1.0F / std::fabs(pixels->scale.y)}));
}

void TextPainter2D::followPath(const text::Layout& layout, const TextPath2D& line, math::Vec2 scale) {
    path = &line;
    blockOrigin = {};
    blockPosition = {};
    blockScale = scale;
    blockRotation = 0.0F;
    pixels.reset();
    pathBaseline = layout.lines.empty() ? 0.0F : layout.lines.front().baseline;
    pathStart = line.wrap(line.getTextStart(layout.size.x * scale.x));
}

SpriteInstance2D TextPainter2D::placeGlyph(const text::Layout::Glyph& glyph, math::Vec2 offset, math::Color color, math::Color flash) const noexcept {
    const Frame frame = getFrame(getMiddle(glyph));
    const float above = glyph.baseline - glyph.position.y;
    math::Vec2 pen = place(math::Vec2{glyph.position.x, glyph.baseline} + offset, frame);
    if (pixels) {
        pen.x += lineShift.x;
        pen.y = glyph.baseline == lineBaseline ? pixels->snapY(pen.y) : pen.y + lineShift.y;
    }

    return {
        .position = pen,
        .size = glyph.size * blockScale,
        .source = glyph.source,
        .pivot = {0.0F, glyph.size.y > 0.0F ? above / glyph.size.y : 0.0F},
        .rotation = frame.rotation,
        .color = color * blockTint,
        .flash = flash * blockTint,
    };
}

// Rich text draws in layers: backgrounds, glows, shadows, images, outlines, glyphs, and then the lines over the text.
void TextPainter2D::paintRichText(const text::Layout& layout, math::Vec2 position, const Target& canvas, math::Vec2 scale, math::Color tint, const std::optional<PixelGrid>& grid) {
    clear();
    target = canvas;
    blockPosition = position;
    blockOrigin = {};
    blockScale = scale;
    blockRotation = 0.0F;
    blockTint = tint;
    pixels = grid;
    path = nullptr;
    paintRichLayers(layout);
}

void TextPainter2D::paintRichTextOnPath(const text::Layout& layout, const TextPath2D& line, const Target& canvas, math::Vec2 scale, math::Color tint) {
    clear();
    target = canvas;
    followPath(layout, line, scale);
    blockTint = tint;
    paintRichLayers(layout);
}

void TextPainter2D::paintRichLayers(const text::Layout& layout) {
    paintBoxes(layout, true, blockTint);
    paintGlows(layout);
    paintShadows(layout);

    layerStart = batchCount;
    for (const text::Layout::Image& image : layout.images) {
        const float middle = image.rect.getCenter().x;
        if (image.visible && isOnPath(middle)) {
            followLine(layout, image.character);
            const Frame frame = getFrame(middle);
            const SpriteInstance2D placed{.position = place(image.rect.getMin(), frame) + lineShift, .size = image.rect.getSize() * blockScale, .source = image.source, .pivot = {}, .rotation = frame.rotation, .color = image.color * blockTint};
            if (isShown(placed, 0.0F)) {
                add(Program2D::Sprite, image.texture, GpuInstance2D::make(*image.texture.getResource(), placed));
            }
        }
    }

    paintOutlines(layout);
    paintGlyphs(layout);
    paintBoxes(layout, false, blockTint);
}

void TextPainter2D::paintBoxes(const text::Layout& layout, bool underText, math::Color tint) {
    layerStart = batchCount;
    using Kind = text::Layout::Box::Kind;
    for (const text::Layout::Box& box : layout.boxes) {
        const bool under = box.kind == Kind::Background || box.kind == Kind::CellBackground;
        if (!box.visible || under != underText || box.rect.isEmpty()) {
            continue;
        }

        if (path != nullptr) {
            paintBoxOnPath(box.rect, box.color * tint);
            continue;
        }

        if (blockRotation != 0.0F) {
            addBox({.position = place(box.rect.getMin(), getBlockFrame()), .size = getShownSize(box.rect.getSize() * blockScale), .pivot = {}, .rotation = blockRotation, .color = box.color * tint});
            continue;
        }

        const math::Rect2D area = placeBox(layout, box);
        const SpriteInstance2D placed{.position = area.getMin(), .size = area.getSize(), .pivot = {}, .color = box.color * tint};
        addBox(placed);
    }
}

// A box on a path, such as an underline or a background, draws one piece along each line of the path that it covers, within the ends of an open path and once around a closed one. Each piece starts within the first lap of a closed path, so the end of its line always lies past it.
void TextPainter2D::paintBoxOnPath(const math::Rect2D& rect, math::Color color) {
    const float length = path->getLength();
    float from = pathStart + rect.x * blockScale.x;
    float to = pathStart + rect.getRight() * blockScale.x;
    if (path->isClosed()) {
        const float wrapped = path->wrap(from);
        to = wrapped + std::min(to - from, length);
        from = wrapped;
    } else {
        from = std::max(from, 0.0F);
        to = std::min(to, length);
    }

    const float lift = (rect.y - pathBaseline) * blockScale.y - path->getDistance();
    const float height = rect.height * blockScale.y;
    while (from < to) {
        if (from >= length) {
            from -= length;
            to -= length;
        }

        const float end = std::min(to, path->getLineEnd(from));
        const TextPath2D::Frame at = path->getFrame(from);
        const math::Vec2 down{-at.tangent.y, at.tangent.x};
        const SpriteInstance2D placed{.position = at.point + down * lift, .size = {end - from, height}, .pivot = {}, .rotation = std::atan2(at.tangent.y, at.tangent.x), .color = color};
        addBox(placed);
        from = end;
    }
}

// A glow is the outline of the glyph grown by half the glow width and softened over the other half, so it fades out a glow width away from the edge of the outline. Only the glyphs of distance fields glow.
void TextPainter2D::paintGlows(const text::Layout& layout) {
    layerStart = batchCount;
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        followLine(layout, glyph.character);
        const text::Layout::Look& look = layout.looks[glyph.look];
        if (!glyph.visible || !isOnPath(getMiddle(glyph)) || !look.glow || !look.font->isDistanceField() || glyph.image.isValid()) {
            continue;
        }

        const float half = look.glow->width * 0.5F;
        GpuInstance2D::TextParameters glow = getParameters(look, glyph);
        glow.outline = look.font->toDistance(look.outlineWidth + half, look.size);
        glow.softness = look.font->toDistance(half, look.size);
        const math::Color color = look.glow->color.withAlpha(look.glow->color.a * glyph.color.a);
        const SpriteInstance2D placed = placeGlyph(glyph, {}, math::Color::transparent(), color);
        addGlyph(Program2D::Text, *look.font, glyph, placed, glow);
    }
}

void TextPainter2D::paintShadows(const text::Layout& layout) {
    layerStart = batchCount;
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        followLine(layout, glyph.character);
        const text::Layout::Look& look = layout.looks[glyph.look];
        if (!glyph.visible || !isOnPath(getMiddle(glyph)) || !look.shadow) {
            continue;
        }

        const math::Color color = look.shadow->color.withAlpha(look.shadow->color.a * glyph.color.a);
        if (glyph.image.isValid()) {
            addColorGlyph(glyph, placeGlyph(glyph, look.shadow->offset, color, color.withAlpha(1.0F)));
            continue;
        }

        const bool field = look.font->isDistanceField();
        const float outline = look.font->toDistance(look.outlineWidth, look.size);
        const math::Color flash = field ? color.withAlpha(outline > 0.0F ? color.a : 0.0F) : color.withAlpha(1.0F);
        GpuInstance2D::TextParameters shadow = getParameters(look, glyph);
        shadow.outline = outline;
        shadow.softness = look.font->toDistance(look.shadow->blur, look.size);
        const SpriteInstance2D placed = placeGlyph(glyph, look.shadow->offset, color, flash);
        addGlyph(field ? Program2D::Text : Program2D::Sprite, *look.font, glyph, placed, shadow);
    }
}

// Every outline lies under every fill, so the outline of a letter never covers the letters next to it.
void TextPainter2D::paintOutlines(const text::Layout& layout) {
    layerStart = batchCount;
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        followLine(layout, glyph.character);
        const text::Layout::Look& look = layout.looks[glyph.look];
        const float outline = look.font->toDistance(look.outlineWidth, look.size);
        if (!glyph.visible || !isOnPath(getMiddle(glyph)) || !look.font->isDistanceField() || glyph.image.isValid() || outline <= 0.0F) {
            continue;
        }

        const math::Color flash = look.outlineColor.withAlpha(look.outlineColor.a * glyph.color.a);
        GpuInstance2D::TextParameters parameters = getParameters(look, glyph);
        parameters.outline = outline;
        const SpriteInstance2D placed = placeGlyph(glyph, {}, math::Color::transparent(), flash);
        addGlyph(Program2D::Text, *look.font, glyph, placed, parameters);
    }
}

// A synthetic bold bitmap glyph draws a second copy a native pixel to the right, and a color glyph draws in its own colors with the alpha of its color.
void TextPainter2D::paintGlyphs(const text::Layout& layout) {
    layerStart = batchCount;
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        followLine(layout, glyph.character);
        if (!glyph.visible || !isOnPath(getMiddle(glyph))) {
            continue;
        }

        if (glyph.image.isValid()) {
            addColorGlyph(glyph, placeGlyph(glyph, {}, math::Color::white().withAlpha(glyph.color.a), math::Color::transparent()));
            continue;
        }

        const text::Layout::Look& look = layout.looks[glyph.look];
        const GpuInstance2D::TextParameters parameters = getParameters(look, glyph);
        const SpriteInstance2D placed = placeGlyph(glyph, {}, glyph.color, math::Color::transparent());
        if (look.gradient && look.font->isDistanceField()) {
            addGradientGlyph(*look.font, layout, glyph, placed, parameters, *look.gradient);
            continue;
        }

        const Program2D program = look.font->isDistanceField() ? Program2D::Text : Program2D::Sprite;
        addGlyph(program, *look.font, glyph, placed, parameters);

        if (look.emboldenOffset > 0.0F) {
            const SpriteInstance2D copy = placeGlyph(glyph, {look.emboldenOffset, 0.0F}, glyph.color, math::Color::transparent());
            addGlyph(program, *look.font, glyph, copy, parameters);
        }
    }
}

} // namespace haylen::graphics2d
