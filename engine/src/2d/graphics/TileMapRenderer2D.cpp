#include "haylen/2d/graphics/TileMapRenderer2D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/text/Font.hpp"

namespace haylen::graphics2d {

const TileMapRenderer2D::DrawOptions& TileMapRenderer2D::kDefaultOptions = *new const DrawOptions();

TileMapRenderer2D::TileMapRenderer2D(std::shared_ptr<const tiled::Map2D> source, std::shared_ptr<text::Font> textFont) : map(std::move(source)), font(std::move(textFont)), revision(map->getRevision()) {}

SpriteFlip2D TileMapRenderer2D::flipsOf(std::uint32_t gid, bool diagonal) noexcept {
    return {.horizontal = (gid & tiled::Map2D::kFlipHorizontal) != 0, .vertical = (gid & tiled::Map2D::kFlipVertical) != 0, .diagonal = diagonal && (gid & tiled::Map2D::kFlipDiagonal) != 0};
}

math::Rect2D TileMapRenderer2D::instanceBounds(const SpriteInstance2D& instance) noexcept {
    const math::Vec2 before = instance.size * instance.pivot;
    const math::Vec2 after = instance.size - before;
    if (instance.rotation == 0.0F && !instance.flip.diagonal) {
        return math::Rect2D::fromMinMax(instance.position - before, instance.position + after);
    }

    // A turned tile stays inside the circle around its pivot that reaches its farthest corner.
    const float reach = math::Vec2::max(before, after).getLength();
    return math::Rect2D::fromCenter(instance.position, {reach * 2.0F, reach * 2.0F});
}

math::Color TileMapRenderer2D::fade(math::Color color, float opacity) noexcept {
    return color.withAlpha(color.a * opacity);
}

DrawOrder2D TileMapRenderer2D::groundOrder(const DrawOrder2D& order, float ground, float standing) noexcept {
    DrawOrder2D placed = order;
    placed.depth = ground;
    placed.sortOffset = order.sortOffset + ground - standing;
    return placed;
}

TileMapRenderer2D::Inherited TileMapRenderer2D::inherit(const Inherited& parent, const tiled::Layer2D& layer) noexcept {
    const math::Color tint = parent.tint * layer.tint;
    return {
        .origin = parent.origin,
        .offset = parent.offset + layer.offset,
        .parallax = {parent.parallax.x * layer.parallax.x, parent.parallax.y * layer.parallax.y},
        .tint = tint.withAlpha(tint.a * layer.opacity),
        .visible = parent.visible && layer.visible,
    };
}

void TileMapRenderer2D::update(float deltaSeconds) {
    if (!(deltaSeconds >= 0.0F) || !std::isfinite(deltaSeconds)) {
        throw std::invalid_argument(std::format("The tiles of a map update by a finite time step of zero or more seconds, while they were given {}.", deltaSeconds));
    }

    time += deltaSeconds;
}

math::Vec2 TileMapRenderer2D::parallaxOffset(const Inherited& state, const View& view) const noexcept {
    const math::Vec2 shift = view.center - (state.origin + map->parallaxOrigin);
    return {shift.x * (1.0F - state.parallax.x), shift.y * (1.0F - state.parallax.y)};
}

std::uint32_t TileMapRenderer2D::animatedTileId(const tiled::Tile2D& tile) const noexcept {
    float total = 0.0F;
    for (const tiled::Tile2D::AnimationFrame& frame : tile.animation) {
        total += frame.duration;
    }

    if (total <= 0.0F) {
        return tile.animation.front().tileId;
    }

    auto elapsed = static_cast<float>(std::fmod(time, static_cast<double>(total)));
    for (const tiled::Tile2D::AnimationFrame& frame : tile.animation) {
        if (elapsed < frame.duration) {
            return frame.tileId;
        }

        elapsed -= frame.duration;
    }

    return tile.animation.back().tileId;
}

void TileMapRenderer2D::draw(Renderer2D& renderer, const View& view, const DrawOptions& options) {
    followMap();
    for (const tiled::Layer2D& layer : map->layers) {
        drawTree(renderer, layer, {.origin = options.offset}, view, options);
    }
}

void TileMapRenderer2D::drawLayer(Renderer2D& renderer, std::string_view name, const View& view, const DrawOptions& options) {
    followMap();

    // The inherited state of a nested layer comes from the groups above it, so the walk starts at the top.
    // clang-format off
    const auto walk = [&](const auto& self, const std::vector<tiled::Layer2D>& layers, const Inherited& parent) -> bool {
        for (const tiled::Layer2D& layer : layers) {
            if (layer.name == name) {
                drawTree(renderer, layer, parent, view, options);
                return true;
            }

            if (self(self, layer.layers, inherit(parent, layer))) {
                return true;
            }
        }

        return false;
    };
    // clang-format on
    if (!walk(walk, map->layers, {.origin = options.offset})) {
        throw std::invalid_argument("The map has no layer named \"" + std::string(name) + "\".");
    }
}

void TileMapRenderer2D::drawTree(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& parent, const View& view, const DrawOptions& options) {
    const Inherited state = inherit(parent, layer);
    if (!state.visible) {
        return;
    }

    // A layer whose blend mixes with what lies below draws into a group that composites with that blend over what the layers under it drew.
    const bool grouped = graphics::BlendMode::readsBackdrop(layer.blend);
    DrawOptions blended = options;
    blended.order.blend = grouped ? graphics::BlendMode::Type::Alpha : layer.blend;
    if (grouped) {
        DrawOrder2D order = options.order;
        order.blend = layer.blend;
        renderer.beginGroup({.order = order});
    }

    switch (layer.kind) {
    case tiled::Layer2D::Kind::Tile:
        drawTiles(renderer, layer, state, view, blended);
        break;
    case tiled::Layer2D::Kind::Object:
        drawObjects(renderer, layer, state, view, blended);
        break;
    case tiled::Layer2D::Kind::Image:
        drawImage(renderer, layer, state, view, blended.order);
        break;
    case tiled::Layer2D::Kind::Group:
        for (const tiled::Layer2D& child : layer.layers) {
            drawTree(renderer, child, state, view, options);
        }

        break;
    }

    if (grouped) {
        renderer.endGroup();
    }
}

TileMapRenderer2D::RegionKey TileMapRenderer2D::regionOf(int column, int row, float ground, bool rows) noexcept {
    // Rows group the cells that stand on the same y, which covers the diagonals of isometric maps too.
    const int block = static_cast<int>(std::floor(static_cast<float>(column) / kRegionCells));
    const long band = rows ? std::lround(ground) : static_cast<long>(std::floor(static_cast<float>(row) / kRegionCells));
    return {band, block};
}

void TileMapRenderer2D::bake(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, LayerCache& cache, bool rows) const {
    std::map<RegionKey, Region> regions;
    const math::Color color = state.tint;
    const bool partial = cache.baked;

    // clang-format off
    const auto place = [&](int column, int row, std::uint32_t gid) {
        const math::Vec2 anchor = map->getCellAnchor(column, row) + state.offset;
        const RegionKey key = regionOf(column, row, anchor.y, rows);
        if (partial && !cache.stale.contains(key)) {
            return;
        }

        const tiled::Map2D::TilesetReference* reference = map->findTileset(gid);
        if (reference == nullptr) {
            throw std::invalid_argument("A tile layer uses the tile \"" + std::to_string(tiled::Map2D::tileId(gid)) + "\", which no tileset of the map holds.");
        }

        const tiled::Tileset2D& tileset = *reference->tileset;
        const std::uint32_t localId = tiled::Map2D::tileId(gid) - reference->firstGid;
        SpriteInstance2D instance = tileInstance(tileset, localId, gid, anchor);
        instance.color = color;

        Region& region = regions[key];
        region.ground = anchor.y;
        region.bounds = region.runs.empty() ? instanceBounds(instance) : region.bounds.merged(instanceBounds(instance));

        const tiled::Tile2D* tile = tileset.findTile(localId);
        const bool animated = tile != nullptr && !tile->animation.empty();
        const graphics::Texture& texture = tileset.getTexture(localId);
        const bool continues = !region.runs.empty() && region.runs.back().texture == texture && region.runs.back().animated.empty() != animated;
        if (!continues) {
            region.runs.push_back({.texture = texture});
        }

        if (animated) {
            region.runs.back().animated.push_back({.tileset = &tileset, .tile = tile, .instance = instance});
        } else {
            region.runs.back().instances.push_back(instance);
        }
    };
    // clang-format on

    if (partial) {
        for (const tiled::Map2D::CellArea& area : findStaleAreas(cache, rows)) {
            map->forEachCell(layer, area, place);
        }
    } else {
        map->forEachCell(layer, place);
    }

    // Stale regions whose cells all emptied disappear, and the others replace their old batches.
    if (partial) {
        for (const RegionKey& key : cache.stale) {
            cache.regions.erase(key);
        }
    }

    for (auto& [key, region] : regions) {
        for (Run& run : region.runs) {
            if (!run.instances.empty()) {
                run.batch = renderer.createStaticBatch(run.texture, run.instances);
                run.instances = {};
            }
        }

        cache.regions.insert_or_assign(key, std::move(region));
    }

    cache.stale.clear();
    cache.offset = state.offset;
    cache.baked = true;
}

// Regions that stand on one y share their block of columns with others, whose cells the bake skips, so each block is walked once.
std::vector<tiled::Map2D::CellArea> TileMapRenderer2D::findStaleAreas(const LayerCache& cache, bool rows) {
    std::vector<tiled::Map2D::CellArea> areas;
    std::set<int> blocks;
    for (const auto& [band, block] : cache.stale) {
        const int left = block * kRegionCells;
        if (!rows) {
            const int top = static_cast<int>(band) * kRegionCells;
            areas.push_back({.left = left, .top = top, .right = left + kRegionCells, .bottom = top + kRegionCells});
        } else if (blocks.insert(block).second) {
            areas.push_back({.left = left, .top = std::numeric_limits<int>::min(), .right = left + kRegionCells, .bottom = std::numeric_limits<int>::max()});
        }
    }

    return areas;
}

void TileMapRenderer2D::drawTiles(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options) {
    LayerCache& cache = caches[{layer.id, options.ysort}];
    if (!cache.baked || !cache.stale.empty()) {
        bake(renderer, layer, state, cache, options.ysort);
    }

    // Baked batches hold the layer offsets, so only the map origin and the parallax move them at draw time.
    const math::Vec2 shift = state.origin + parallaxOffset(state, view);
    for (const auto& [key, region] : cache.regions) {
        if (view.visible && !region.bounds.translated(shift).intersects(*view.visible)) {
            continue;
        }

        const float ground = region.ground + shift.y;
        for (const Run& run : region.runs) {
            if (run.batch.isValid()) {
                const float standing = run.batch.getBounds().getBottom() + shift.y;
                renderer.drawStatic(run.batch, options.ysort ? groundOrder(options.order, ground, standing) : options.order, shift);
                continue;
            }

            // Animated tiles may change texture from frame to frame when they come from an image collection.
            for (const AnimatedTile& animated : run.animated) {
                const std::uint32_t frame = animatedTileId(*animated.tile);
                SpriteInstance2D instance = animated.instance;
                instance.source = animated.tileset->getSource(frame);
                instance.position += shift;
                renderer.drawBatch(animated.tileset->getTexture(frame), std::span(&instance, 1), options.ysort ? groundOrder(options.order, ground, instance.position.y) : options.order);
            }
        }
    }
}

std::vector<std::size_t> TileMapRenderer2D::drawnObjects(const tiled::Layer2D& layer) {
    std::vector<std::size_t> drawn;
    for (std::size_t index = 0; index < layer.objects.size(); ++index) {
        const tiled::Object2D& object = layer.objects[index];
        if (object.visible && (object.shape == tiled::Object2D::Shape::Tile || object.shape == tiled::Object2D::Shape::Text)) {
            drawn.push_back(index);
        }
    }

    if (!layer.indexDrawOrder) {
        std::stable_sort(drawn.begin(), drawn.end(), [&layer](std::size_t lhs, std::size_t rhs) { return layer.objects[lhs].position.y < layer.objects[rhs].position.y; });
    }

    return drawn;
}

void TileMapRenderer2D::drawObjects(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options) {
    // Each layer sorts its objects once, and again after an edit of the map changes the layer.
    auto drawn = objectOrders.find(layer.id);
    if (drawn == objectOrders.end()) {
        drawn = objectOrders.emplace(layer.id, drawnObjects(layer)).first;
    }

    const math::Vec2 shift = state.origin + state.offset + parallaxOffset(state, view);
    for (const std::size_t index : drawn->second) {
        const tiled::Object2D* object = &layer.objects[index];
        const math::Vec2 position = map->objectToWorld(object->position) + shift;
        if (object->shape == tiled::Object2D::Shape::Text) {
            if (font == nullptr) {
                throw std::logic_error("Drawing Tiled text objects needs a font.");
            }

            const tiled::Object2D::Text& text = object->text;
            using HorizontalAlign = tiled::Object2D::HorizontalAlign;
            using VerticalAlign = tiled::Object2D::VerticalAlign;
            const text::Alignment align = text.horizontalAlign == HorizontalAlign::Center ? text::Alignment::Center : (text.horizontalAlign == HorizontalAlign::Right ? text::Alignment::Right : (text.horizontalAlign == HorizontalAlign::Justify ? text::Alignment::Fill : text::Alignment::Left));
            const float height = font->measure(text.text, {.size = text.pixelSize, .maxWidth = text.wrap ? object->size.x : 0.0F, .bold = text.bold, .italic = text.italic}).y;
            const float slack = object->size.y - height;
            const float down = text.verticalAlign == VerticalAlign::Center ? slack * 0.5F : (text.verticalAlign == VerticalAlign::Bottom ? slack : 0.0F);
            const float across = align == text::Alignment::Center ? object->size.x * 0.5F : (align == text::Alignment::Right ? object->size.x : 0.0F);
            const math::Vec2 origin = tiled::MapQuery2D::rotateAround(position + math::Vec2{across, down}, position, object->rotation);
            const DrawOrder2D order = options.ysort ? groundOrder(options.order, position.y + object->size.y, origin.y) : options.order;
            renderer.drawText(*font, text.text, origin, {.size = text.pixelSize, .color = fade(state.tint * text.color, object->opacity), .align = align, .maxWidth = text.wrap ? object->size.x : 0.0F, .anchor = {align == text::Alignment::Center ? 0.5F : (align == text::Alignment::Right ? 1.0F : 0.0F), 0.0F}, .rotation = object->rotation, .bold = text.bold, .italic = text.italic, .underline = text.underline, .strike = text.strikeout}, order);
            continue;
        }

        const tiled::Map2D::TilesetReference* reference = map->findTileset(object->gid);
        if (reference == nullptr) {
            throw std::invalid_argument("A tile object uses the tile \"" + std::to_string(tiled::Map2D::tileId(object->gid)) + "\", which no tileset of the map holds.");
        }

        const tiled::Tileset2D& tileset = *reference->tileset;
        std::uint32_t localId = tiled::Map2D::tileId(object->gid) - reference->firstGid;
        if (const tiled::Tile2D* tile = tileset.findTile(localId); tile != nullptr && !tile->animation.empty()) {
            localId = animatedTileId(*tile);
        }

        const math::Rect2D source = tileset.getSource(localId);
        const SpriteInstance2D instance{
            .position = position,
            .size = object->size.isZero() ? source.getSize() : object->size,
            .source = source,
            .pivot = tiled::MapQuery2D::alignmentPivot(tileset.objectAlignment, map->orientation),
            .rotation = object->rotation,
            .color = fade(state.tint, object->opacity),
            .flip = flipsOf(object->gid, false),
        };

        if (!view.visible || instanceBounds(instance).intersects(*view.visible)) {
            const float ground = instance.position.y + instance.size.y * (1.0F - instance.pivot.y);
            renderer.drawBatch(tileset.getTexture(localId), std::span(&instance, 1), options.ysort ? groundOrder(options.order, ground, instance.position.y) : options.order);
        }
    }
}

void TileMapRenderer2D::drawImage(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOrder2D& order) {
    if (!layer.texture.isValid()) {
        return;
    }

    const math::Vec2 size = layer.texture.getSize();
    const math::Vec2 origin = state.origin + state.offset + parallaxOffset(state, view);
    if (!layer.repeatX && !layer.repeatY) {
        renderer.draw({.texture = layer.texture, .position = origin, .pivot = {0.0F, 0.0F}, .color = state.tint, .order = order});
        return;
    }

    if (!view.visible) {
        throw std::invalid_argument("Repeated image layers need the visible area of the view.");
    }

    // Repeated images cover the visible area with copies aligned to the layer origin, counted rather than stepped so far places never stall on float precision.
    const math::Rect2D& visible = *view.visible;
    const auto firstCopy = [](float start, float from, float step) { return from + std::floor((start - from) / step) * step; };
    const float left = layer.repeatX ? firstCopy(visible.getLeft(), origin.x, size.x) : origin.x;
    const float top = layer.repeatY ? firstCopy(visible.getTop(), origin.y, size.y) : origin.y;
    const double columns = layer.repeatX ? std::ceil(static_cast<double>(visible.getRight() - left) / size.x) : 1.0;
    const double rows = layer.repeatY ? std::ceil(static_cast<double>(visible.getBottom() - top) / size.y) : 1.0;
    if (!(columns * rows <= kMaxCopies)) {
        throw std::invalid_argument(std::format("The image layer \"{}\" would draw more than 65536 copies to fill the view. Give it a larger image or show a smaller part of the map.", layer.name));
    }

    imageCopies.clear();
    for (int row = 0; row < static_cast<int>(rows); ++row) {
        for (int column = 0; column < static_cast<int>(columns); ++column) {
            imageCopies.push_back({.position = {left + static_cast<float>(column) * size.x, top + static_cast<float>(row) * size.y}, .size = size, .pivot = {0.0F, 0.0F}, .color = state.tint});
        }
    }

    renderer.drawBatch(layer.texture, imageCopies, order);
}

void TileMapRenderer2D::followMap() {
    if (map->getRevision() == revision) {
        return;
    }

    const std::optional<std::span<const tiled::Map2D::Change>> changes = map->getChangesSince(revision);
    revision = map->getRevision();
    if (!changes) {
        caches.clear();
        objectOrders.clear();
        return;
    }

    for (const tiled::Map2D::Change& change : *changes) {
        if (change.kind == tiled::Map2D::Change::Kind::Cells) {
            markStale(change);
            continue;
        }

        caches.erase({change.layer, false});
        caches.erase({change.layer, true});
        objectOrders.erase(change.layer);
    }
}

// Only the regions of the changed cells bake again, in every cache of the layer that baked already.
void TileMapRenderer2D::markStale(const tiled::Map2D::Change& change) {
    for (const bool rows : {false, true}) {
        const auto cache = caches.find({change.layer, rows});
        if (cache == caches.end() || !cache->second.baked) {
            continue;
        }

        for (int row = change.row; row < change.row + change.height; ++row) {
            for (int column = change.column; column < change.column + change.width; ++column) {
                cache->second.stale.insert(regionOf(column, row, map->getCellAnchor(column, row).y + cache->second.offset.y, rows));
            }
        }
    }
}

SpriteInstance2D TileMapRenderer2D::tileInstance(const tiled::Tileset2D& tileset, std::uint32_t localId, std::uint32_t gid, math::Vec2 anchor) const {
    const tiled::Map2D::PlacedTile placed = map->placeTile(tileset, localId, gid, anchor);
    return {
        .position = placed.center,
        .size = placed.size,
        .source = placed.source,
        .pivot = {0.5F, 0.5F},
        .rotation = placed.rotation,
        .flip = flipsOf(placed.flips, true),
    };
}

} // namespace haylen::graphics2d
