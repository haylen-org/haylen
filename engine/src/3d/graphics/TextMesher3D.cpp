#include "3d/graphics/TextMesher3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "haylen/text/Font.hpp"

namespace haylen::graphics3d {

TextMesher3D::TextMesher3D(ImageSource glyphImages) : images(std::move(glyphImages)) {}

void TextMesher3D::begin(const text::Layout& layout, const Placement& value) {
    data.positions.clear();
    data.normals.clear();
    data.uv0.clear();
    data.uv1.clear();
    data.colors.clear();
    data.indices.clear();
    data.submeshes.clear();
    batches.clear();
    pieces.clear();
    layerStart = 0;
    placement = value;
    multiplier = value.tint.getLinear();
    origin = layout.size * value.anchor;
    if (value.path != nullptr) {
        pathBaseline = layout.lines.empty() ? 0.0F : layout.lines.front().baseline;
        pathStart = value.path->getTextStart(layout.size.x * value.pixelSize);
    }
}

// The triangles of the batches follow one another, and the batches that hold no triangle leave.
void TextMesher3D::finish() {
    gatherPieces();
    std::uint32_t first = 0;
    for (Batch& batch : batches) {
        batch.firstIndex = first;
        first += batch.indexCount;
    }

    std::erase_if(batches, [](const Batch& batch) { return batch.indexCount == 0; });
    for (std::size_t index = 0; index < batches.size(); ++index) {
        data.submeshes.push_back({.firstIndex = batches[index].firstIndex, .indexCount = batches[index].indexCount, .material = static_cast<std::uint32_t>(index)});
    }
}

// The glyphs of a layer that change between several pages or fonts come in many pieces of a few batches, whose triangles move together, so each page costs one draw. A text on one page has its triangles in order already.
void TextMesher3D::gatherPieces() {
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        const std::size_t end = index + 1 < pieces.size() ? pieces[index + 1].firstIndex : data.indices.size();
        pieces[index].indexCount = static_cast<std::uint32_t>(end) - pieces[index].firstIndex;
        batches[pieces[index].batch].indexCount += pieces[index].indexCount;
    }

    if (std::ranges::is_sorted(pieces, {}, &Piece::batch)) {
        return;
    }

    std::ranges::sort(pieces, {}, [](const Piece& piece) { return std::pair(piece.batch, piece.firstIndex); });
    gathered.clear();
    for (const Piece& piece : pieces) {
        const auto from = data.indices.begin() + static_cast<std::ptrdiff_t>(piece.firstIndex);
        gathered.insert(gathered.end(), from, from + static_cast<std::ptrdiff_t>(piece.indexCount));
    }

    data.indices.swap(gathered);
}

void TextMesher3D::useLook(const Look& look) {
    if (layerStart == batches.size() && !batches.empty()) {
        --layerStart;
    }

    if (!pieces.empty() && batches[pieces.back().batch].look == look) {
        return;
    }

    const auto layer = batches.begin() + static_cast<std::ptrdiff_t>(layerStart);
    const auto known = std::ranges::find(layer, batches.end(), look, &Batch::look);
    openBatch = static_cast<std::size_t>(known - batches.begin());
    if (known == batches.end()) {
        batches.push_back({.look = look});
    }

    pieces.push_back({.batch = openBatch, .firstIndex = static_cast<std::uint32_t>(data.indices.size())});
}

math::Box3D TextMesher3D::getBox() const {
    return data.positions.empty() ? math::Box3D{} : math::Box3D::bounds(data.positions);
}

float TextMesher3D::getAlong(float middle) const noexcept {
    return pathStart + middle * placement.pixelSize;
}

bool TextMesher3D::isOnPath(float middle) const noexcept {
    if (placement.path == nullptr || placement.path->isClosed()) {
        return true;
    }

    const float along = getAlong(middle);
    return along >= 0.0F && along <= placement.path->getLength();
}

// The middle of a piece of the text sits on the path with the baseline that the path follows, away from it along its normal by the distance.
TextMesher3D::Frame TextMesher3D::getFrame(float middle) const noexcept {
    if (placement.path == nullptr) {
        return {.local = origin};
    }

    const math::CurveFrame3D at = placement.path->getFrame(getAlong(middle));
    return {.local = {middle, pathBaseline}, .position = at.position + at.normal * placement.path->getDistance(), .right = at.tangent, .up = at.normal};
}

// The layout points down along y, and the mesh points up.
math::Vec3 TextMesher3D::place(math::Vec2 point, const Frame& frame) const noexcept {
    const math::Vec2 moved = (point - frame.local) * placement.pixelSize;
    return frame.position + frame.right * moved.x - frame.up * moved.y;
}

float TextMesher3D::getMiddle(const text::Layout::Glyph& glyph) noexcept {
    return glyph.position.x + glyph.size.x * 0.5F;
}

void TextMesher3D::addVertex(math::Vec3 position, math::Vec3 normal, const Corner& corner, math::Vec2 region) {
    data.positions.push_back(position);
    data.normals.push_back(normal);
    data.uv0.push_back(corner.uv);
    data.uv1.push_back(region);
    data.colors.push_back(corner.color * multiplier);
}

// The corners run counter-clockwise as the reader sees them, and the polygon is convex, so a fan of its first corner covers it.
void TextMesher3D::addPolygon(std::span<const Corner> corners, const Frame& frame, math::Vec2 region) {
    if (corners.size() < 3) {
        return;
    }

    const auto first = static_cast<std::uint32_t>(data.positions.size());
    const math::Vec3 normal = math::Vec3::cross(frame.right, frame.up);
    for (const Corner& corner : corners) {
        addVertex(place(corner.point, frame), normal, corner, region);
    }

    for (std::uint32_t index = 2; index < corners.size(); ++index) {
        data.indices.insert(data.indices.end(), {first, first + index - 1, first + index});
    }
}

void TextMesher3D::addRect(const math::Rect2D& rect, const math::Rect2D& uv, math::Color color) {
    const math::Color light = color.getLinear();
    const std::array<Corner, 4> corners{{
        {.point = {rect.x, rect.y}, .uv = {uv.x, uv.y}, .color = light},
        {.point = {rect.x, rect.getBottom()}, .uv = {uv.x, uv.getBottom()}, .color = light},
        {.point = {rect.getRight(), rect.getBottom()}, .uv = {uv.getRight(), uv.getBottom()}, .color = light},
        {.point = {rect.getRight(), rect.y}, .uv = {uv.getRight(), uv.y}, .color = light},
    }};
    addPolygon(corners, getFrame(rect.getCenter().x), {});
}

// The glyph of a distance field reads its texels by their place in its region, whose corner and size the second coordinates hold, one side in each, the corner in 14 bits and the size in 10, and a glyph of an image reads the texture itself. A skewed glyph leans around its baseline.
void TextMesher3D::addGlyph(const text::Layout::Glyph& glyph, const text::Layout::Look& look, const math::Rect2D& source, math::Vec2 offset, math::Color color, const std::optional<Ramp>& ramp) {
    const Look& shown = batches[openBatch].look;
    math::Rect2D uv{0.0F, 0.0F, source.width, source.height};
    math::Vec2 region{};
    if (glyph.image.isValid()) {
        uv = {0.0F, 0.0F, 1.0F, 1.0F};
    } else if (shown.image) {
        const math::Vec2 size = shown.texture.getSize();
        uv = {source.x / size.x, source.y / size.y, source.width / size.x, source.height / size.y};
    } else {
        region = {std::round(source.x) * 1024.0F + std::round(source.width), std::round(source.y) * 1024.0F + std::round(source.height)};
    }

    const math::Rect2D box{glyph.position.x, glyph.position.y, glyph.size.x, glyph.size.y};
    const math::Color light = color.getLinear();
    const std::array<Corner, 4> corners{{
        {.point = {box.x, box.y}, .uv = {uv.x, uv.y}, .color = light},
        {.point = {box.x, box.getBottom()}, .uv = {uv.x, uv.getBottom()}, .color = light},
        {.point = {box.getRight(), box.getBottom()}, .uv = {uv.getRight(), uv.getBottom()}, .color = light},
        {.point = {box.getRight(), box.y}, .uv = {uv.getRight(), uv.y}, .color = light},
    }};

    const GlyphPlace placed{.frame = getFrame(getMiddle(glyph)), .region = region, .skew = look.skew, .baseline = glyph.baseline, .offset = offset};
    if (ramp) {
        addGradientPieces(corners, placed, *ramp, color);
        return;
    }

    addGlyphPiece(corners, placed);
}

void TextMesher3D::addGlyphPiece(std::span<const Corner> corners, const GlyphPlace& placed) {
    std::array<Corner, kMaxCorners> moved{};
    std::ranges::copy(corners, moved.begin());
    const std::span<Corner> piece(moved.data(), corners.size());
    for (Corner& corner : piece) {
        corner.point.x += placed.skew * (placed.baseline - corner.point.y);
        corner.point += placed.offset;
    }

    addPolygon(piece, placed.frame, placed.region);
}

// The glyph splits at every stop and evenly between them, each piece blending from the color at its start to the color at its end, and shows the first and the last color past the ends of the gradient.
void TextMesher3D::addGradientPieces(std::span<const Corner> corners, const GlyphPlace& placed, const Ramp& ramp, math::Color color) {
    std::array<float, text::Gradient::kMaxStops + kGradientPieces - 1> limits{};
    std::size_t count = 0;
    for (const text::Gradient::Stop& stop : ramp.gradient->getStops()) {
        limits[count++] = stop.offset;
    }

    const float first = limits.front();
    const float last = limits[count - 1];
    for (int piece = 1; piece < kGradientPieces; ++piece) {
        limits[count++] = std::lerp(first, last, static_cast<float>(piece) / static_cast<float>(kGradientPieces));
    }

    std::ranges::sort(limits.begin(), limits.begin() + static_cast<std::ptrdiff_t>(count));
    for (std::size_t index = 0; index <= count; ++index) {
        std::array<Corner, kMaxCorners> started{};
        std::array<Corner, kMaxCorners> kept{};
        std::size_t size = corners.size();
        std::ranges::copy(corners, kept.begin());
        if (index > 0) {
            size = cut(std::span(kept).first(size), ramp, limits[index - 1], true, started);
            kept = started;
        }

        if (index < count) {
            size = cut(std::span(kept).first(size), ramp, limits[index], false, started);
            kept = started;
        }

        const float from = index > 0 ? limits[index - 1] + kPieceInset : first - kPieceInset;
        const float to = index < count ? limits[index] - kPieceInset : last + kPieceInset;
        const std::span<Corner> piece = std::span(kept).first(size);
        for (Corner& corner : piece) {
            const float position = std::max(from, std::min(to, ramp.getPosition(corner.point)));
            corner.color = (ramp.gradient->getColor(position) * color).getLinear();
        }

        addGlyphPiece(piece, placed);
    }
}

std::size_t TextMesher3D::cut(std::span<const Corner> corners, const Ramp& ramp, float limit, bool past, std::array<Corner, kMaxCorners>& kept) noexcept {
    const float side = past ? 1.0F : -1.0F;
    std::size_t count = 0;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const Corner& from = corners[index];
        const Corner& to = corners[(index + 1) % corners.size()];
        const float before = (ramp.getPosition(from.point) - limit) * side;
        const float after = (ramp.getPosition(to.point) - limit) * side;
        if (before >= 0.0F) {
            kept[count++] = from;
        }

        if ((before > 0.0F && after < 0.0F) || (before < 0.0F && after > 0.0F)) {
            const float share = before / (before - after);
            kept[count++] = {.point = math::Vec2::lerp(from.point, to.point, share), .uv = math::Vec2::lerp(from.uv, to.uv, share), .color = from.color};
        }
    }

    return count;
}

TextMesher3D::Ramp TextMesher3D::makeRamp(const text::Layout& layout, const text::Layout::Glyph& glyph, const text::Gradient& gradient) noexcept {
    return {.gradient = &gradient, .line = gradient.getLine(layout.getLineBox(glyph))};
}

TextMesher3D::Edge TextMesher3D::getEdge(const text::Layout::Look& look, const Edge& styled, math::Color fill, const std::optional<text::Gradient>& gradient) const noexcept {
    const float least = placement.contrastOutline * look.size;
    if (least <= 0.0F) {
        return styled;
    }

    // The color in the middle of a gradient stands for the letters that it fills.
    const math::Color drawn = gradient ? fill * gradient->getColor(0.5F) : fill;
    const math::Color shown = drawn * placement.tint.withAlpha(1.0F);
    const bool readable = styled.width > 0.0F && styled.color.a >= 1.0F && math::Color::contrast(styled.color, shown) >= kLeastContrast;
    return {.width = std::max(styled.width, least), .color = readable ? styled.color : shown.getContrastingColor(), .picked = !readable};
}

// A synthetic bold bitmap glyph draws a second copy a native pixel to the right, and only the glyphs of a distance field have outlines, soft edges and weights.
void TextMesher3D::addTextGlyph(const text::Layout::Glyph& glyph, const text::Layout::Look& look, float outline, float softness, math::Vec2 offset, math::Color color, const std::optional<Ramp>& ramp, bool silhouette) {
    const text::Font::Place at = look.font->place(glyph);
    if (at.page == nullptr) {
        return;
    }

    if (!look.font->isDistanceField()) {
        useLook({.texture = *at.page, .image = true, .silhouette = silhouette});
        addGlyph(glyph, look, at.source, offset, color, std::nullopt);
        if (look.emboldenOffset > 0.0F) {
            addGlyph(glyph, look, at.source, offset + math::Vec2{look.emboldenOffset, 0.0F}, color, std::nullopt);
        }

        return;
    }

    const float native = look.font->getNativeSize();
    useLook({.texture = *at.page, .outline = look.font->toDistance(outline, look.size), .softness = look.font->toDistance(softness, look.size), .weight = look.weight * native / look.size, .step = look.font->toDistance(1.0F, native)});
    addGlyph(glyph, look, at.source, offset, color, ramp);
}

void TextMesher3D::addEdge(const text::Layout::Glyph& glyph, const text::Layout::Look& look, const Edge& edge) {
    const math::Color kept = multiplier;
    if (edge.picked) {
        multiplier = math::Color::white().withAlpha(kept.a);
    }

    addTextGlyph(glyph, look, edge.width, 0.0F, {}, edge.color);
    multiplier = kept;
}

// A color glyph shows the picture of its colors with the alpha of the text, and its silhouette in the color of a shadow.
void TextMesher3D::addColorGlyph(const text::Layout::Glyph& glyph, const text::Layout::Look& look, math::Vec2 offset, math::Color color, bool silhouette) {
    useLook({.texture = images(glyph.image), .image = true, .silhouette = silhouette});
    addGlyph(glyph, look, glyph.source, offset, silhouette ? color : math::Color::white().withAlpha(color.a), std::nullopt);
}

void TextMesher3D::buildText(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, const Placement& value) {
    begin(layout, value);
    if (style.shadowColor.a > 0.0F) {
        addPlainGlyphs(layout, style, colors, Layer::Shadow);
    }

    if (style.outlineWidth > 0.0F || value.contrastOutline > 0.0F) {
        addPlainGlyphs(layout, style, colors, Layer::Outline);
    }

    addPlainGlyphs(layout, style, colors, Layer::Fill);
    addBoxes(layout, false, style.color);
    finish();
}

void TextMesher3D::addPlainGlyphs(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, Layer layer) {
    layerStart = batches.size();
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        if (!isOnPath(getMiddle(glyph))) {
            continue;
        }

        const text::Layout::Look& look = layout.looks[glyph.look];
        const bool colored = glyph.image.isValid();
        const math::Color color = layout.getColor(glyph, colors, style.color);
        switch (layer) {
        case Layer::Shadow:
            if (colored) {
                addColorGlyph(glyph, look, style.shadowOffset, style.shadowColor, true);
            } else {
                const Edge edge = getEdge(look, {.width = style.outlineWidth, .color = style.outlineColor}, color, style.gradient);
                addTextGlyph(glyph, look, edge.width, style.shadowBlur, style.shadowOffset, style.shadowColor, std::nullopt, true);
            }

            break;
        case Layer::Outline:
            if (!colored && look.font->isDistanceField()) {
                const Edge edge = getEdge(look, {.width = style.outlineWidth, .color = style.outlineColor}, color, style.gradient);
                addEdge(glyph, look, edge);
            }

            break;
        case Layer::Fill:
            if (colored) {
                addColorGlyph(glyph, look, {}, color, false);
            } else {
                addTextGlyph(glyph, look, 0.0F, 0.0F, {}, color, style.gradient ? std::optional(makeRamp(layout, glyph, *style.gradient)) : std::nullopt);
            }

            break;
        }
    }
}

// What the reveal has not reached keeps its vertices without color, so a text that appears letter by letter keeps one mesh.
float TextMesher3D::getAlpha(const text::Layout::Glyph& glyph) noexcept {
    return glyph.visible ? glyph.color.a : 0.0F;
}

void TextMesher3D::buildRichText(const text::Layout& layout, const Placement& value) {
    begin(layout, value);
    addBoxes(layout, true, math::Color::white());
    addGlows(layout);
    addShadows(layout);
    addImages(layout);
    addOutlines(layout);
    addFills(layout);
    addBoxes(layout, false, math::Color::white());
    finish();
}

void TextMesher3D::addBoxes(const text::Layout& layout, bool underText, math::Color tint) {
    layerStart = batches.size();
    using Kind = text::Layout::Box::Kind;
    for (const text::Layout::Box& box : layout.boxes) {
        const bool under = box.kind == Kind::Background || box.kind == Kind::CellBackground;
        if (under == underText) {
            addBox(box.rect, (box.color * tint).withAlpha(box.visible ? box.color.a * tint.a : 0.0F));
        }
    }
}

// A box on a path, such as an underline or a background, bends along it as a strip whose pieces share the frames between them, within the ends of an open path. A box far longer than a closed path goes around it many times, so its pieces have a bound.
void TextMesher3D::addBox(const math::Rect2D& rect, math::Color color) {
    useLook({.image = true});
    if (placement.path == nullptr) {
        addRect(rect, {0.0F, 0.0F, 1.0F, 1.0F}, color);
        return;
    }

    const TextPath3D& path = *placement.path;
    float from = rect.x;
    float to = rect.getRight();
    if (!path.isClosed()) {
        from = std::max(from, -pathStart / placement.pixelSize);
        to = std::min(to, (path.getLength() - pathStart) / placement.pixelSize);
    }

    if (from > to) {
        return;
    }

    const auto strips = static_cast<std::uint32_t>(std::clamp(std::ceil((to - from) * placement.pixelSize / path.getStep()), 1.0F, kMostPieces));
    const math::Color light = color.getLinear();
    const auto first = static_cast<std::uint32_t>(data.positions.size());
    for (std::uint32_t index = 0; index <= strips; ++index) {
        const float x = std::lerp(from, to, static_cast<float>(index) / static_cast<float>(strips));
        const Frame frame = getFrame(x);
        const math::Vec3 normal = math::Vec3::cross(frame.right, frame.up);
        addVertex(place({x, rect.y}, frame), normal, {.color = light}, {});
        addVertex(place({x, rect.getBottom()}, frame), normal, {.color = light}, {});
        if (index > 0) {
            const std::uint32_t top = first + (index - 1) * 2;
            data.indices.insert(data.indices.end(), {top, top + 1, top + 3, top, top + 3, top + 2});
        }
    }
}

// A glow is the outline of the glyph grown by half the glow width and softened over the other half, so it fades out a glow width away from the edge of the outline. Only the glyphs of distance fields glow.
void TextMesher3D::addGlows(const text::Layout& layout) {
    layerStart = batches.size();
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        const text::Layout::Look& look = layout.looks[glyph.look];
        if (!isOnPath(getMiddle(glyph)) || !look.glow || !look.font->isDistanceField() || glyph.image.isValid()) {
            continue;
        }

        const float half = look.glow->width * 0.5F;
        addTextGlyph(glyph, look, look.outlineWidth + half, half, {}, look.glow->color.withAlpha(look.glow->color.a * getAlpha(glyph)));
    }
}

void TextMesher3D::addShadows(const text::Layout& layout) {
    layerStart = batches.size();
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        const text::Layout::Look& look = layout.looks[glyph.look];
        if (!isOnPath(getMiddle(glyph)) || !look.shadow) {
            continue;
        }

        const math::Color color = look.shadow->color.withAlpha(look.shadow->color.a * getAlpha(glyph));
        if (glyph.image.isValid()) {
            addColorGlyph(glyph, look, look.shadow->offset, color, true);
        } else {
            addTextGlyph(glyph, look, look.outlineWidth, look.shadow->blur, look.shadow->offset, color, std::nullopt, true);
        }
    }
}

void TextMesher3D::addImages(const text::Layout& layout) {
    layerStart = batches.size();
    for (const text::Layout::Image& image : layout.images) {
        if (!image.texture.isValid() || !isOnPath(image.rect.getCenter().x)) {
            continue;
        }

        const math::Vec2 size = image.texture.getSize();
        useLook({.texture = image.texture, .image = true});
        addRect(image.rect, {image.source.x / size.x, image.source.y / size.y, image.source.width / size.x, image.source.height / size.y}, image.color.withAlpha(image.visible ? image.color.a : 0.0F));
    }
}

// Every outline lies under every fill, so the outline of a letter never covers the letters next to it.
void TextMesher3D::addOutlines(const text::Layout& layout) {
    layerStart = batches.size();
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        const text::Layout::Look& look = layout.looks[glyph.look];
        if (!isOnPath(getMiddle(glyph)) || !look.font->isDistanceField() || glyph.image.isValid()) {
            continue;
        }

        const Edge edge = getEdge(look, {.width = look.outlineWidth, .color = look.outlineColor}, glyph.color.withAlpha(1.0F), look.gradient);
        if (edge.width > 0.0F) {
            addEdge(glyph, look, {.width = edge.width, .color = edge.color.withAlpha(edge.color.a * getAlpha(glyph)), .picked = edge.picked});
        }
    }
}

void TextMesher3D::addFills(const text::Layout& layout) {
    layerStart = batches.size();
    for (const text::Layout::Glyph& glyph : layout.glyphs) {
        if (!isOnPath(getMiddle(glyph))) {
            continue;
        }

        const text::Layout::Look& look = layout.looks[glyph.look];
        const math::Color color = glyph.color.withAlpha(getAlpha(glyph));
        if (glyph.image.isValid()) {
            addColorGlyph(glyph, look, {}, color, false);
        } else {
            addTextGlyph(glyph, look, 0.0F, 0.0F, {}, color, look.gradient ? std::optional(makeRamp(layout, glyph, *look.gradient)) : std::nullopt);
        }
    }
}

} // namespace haylen::graphics3d
