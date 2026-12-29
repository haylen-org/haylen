#include "haylen/2d/graphics/TileMapRenderer2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/text/FontFamily.hpp"

namespace haylen::graphics2d {

const TileMapRenderer2D::DrawOptions& TileMapRenderer2D::kDefaultOptions = *new const DrawOptions();

TileMapRenderer2D::TileMapRenderer2D(std::shared_ptr<const tiled::Map2D> source, std::shared_ptr<text::FontFamily> textFamily) : map(std::move(source)), family(std::move(textFamily)), revision(map->getRevision()), tileReach(computeTileReach()) {}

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
    beginDraw(renderer);
    for (const tiled::Layer2D& layer : map->layers) {
        drawTree(renderer, layer, {.origin = options.offset}, view, options);
    }

    bakeAhead(renderer);
}

void TileMapRenderer2D::drawLayer(Renderer2D& renderer, std::string_view name, const View& view, const DrawOptions& options) {
    beginDraw(renderer);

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

    bakeAhead(renderer);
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

int TileMapRenderer2D::blockOf(int cell) noexcept {
    return cell >= 0 ? cell / kBlockCells : (cell + 1) / kBlockCells - 1;
}

void TileMapRenderer2D::addWaiting(LayerCache& cache, const tiled::Map2D::CellArea& area) const {
    for (int row = blockOf(area.top); row <= blockOf(area.bottom - 1); ++row) {
        for (int column = blockOf(area.left); column <= blockOf(area.right - 1); ++column) {
            Block& block = cache.blocks[{row, column}];
            block.bounds = getBlockBounds({row, column}, cache.offset);
            block.waiting = true;
        }
    }
}

// The corners of the block hold every anchor of its cells between them in each orientation, besides the half cell by which staggered maps shift every other row or column.
math::Rect2D TileMapRenderer2D::getBlockBounds(BlockKey block, math::Vec2 offset) const noexcept {
    const int left = block.second * kBlockCells;
    const int top = block.first * kBlockCells;
    const int right = left + kBlockCells - 1;
    const int bottom = top + kBlockCells - 1;
    const std::array<math::Vec2, 4> corners{map->getCellAnchor(left, top), map->getCellAnchor(right, top), map->getCellAnchor(left, bottom), map->getCellAnchor(right, bottom)};
    const math::Vec2 reach = math::Vec2{tileReach, tileReach} + map->tileSize;
    const math::Rect2D anchors = math::Geometry2D::bounds(corners);
    return math::Rect2D::fromMinMax(anchors.getMin() - reach, anchors.getMax() + reach).translated(offset);
}

// A tile stands on its corner within its own diagonal, however its flags turn it.
float TileMapRenderer2D::computeTileReach() const {
    float reach = 0.0F;
    // clang-format off
    const auto cover = [this, &reach](const tiled::Tileset2D& tileset, std::uint32_t tile) {
        const tiled::Map2D::PlacedTile placed = map->placeTile(tileset, tile, 0, {});
        reach = std::max(reach, placed.size.getLength() + (tileset.tileOffset * placed.scale).getLength());
    };
    // clang-format on

    for (const tiled::Map2D::TilesetReference& reference : map->tilesets) {
        const tiled::Tileset2D& tileset = *reference.tileset;
        if (tileset.columns > 0) {
            cover(tileset, 0);
        }

        for (const auto& [id, tile] : tileset.tiles) {
            if (!tile.image.empty()) {
                cover(tileset, id);
            }
        }
    }

    return reach;
}

void TileMapRenderer2D::bake(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, LayerCache& cache, BlockKey key, bool rows) const {
    std::map<RegionKey, Region> regions;
    const math::Color color = state.tint;

    // clang-format off
    const auto place = [&](int column, int row, std::uint32_t gid) {
        const math::Vec2 anchor = map->getCellAnchor(column, row) + cache.offset;
        const tiled::Map2D::TilesetReference* reference = map->findTileset(gid);
        if (reference == nullptr) {
            throw std::invalid_argument("A tile layer uses the tile \"" + std::to_string(tiled::Map2D::tileId(gid)) + "\", which no tileset of the map holds.");
        }

        const tiled::Tileset2D& tileset = *reference->tileset;
        const std::uint32_t localId = tiled::Map2D::tileId(gid) - reference->firstGid;
        SpriteInstance2D instance = tileInstance(tileset, localId, gid, anchor);
        instance.color = color;

        // Rows group the cells that stand on the same y, which covers the diagonals of isometric maps too.
        Region& region = regions[{rows ? std::lround(anchor.y) : key.first, key}];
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

    const int left = key.second * kBlockCells;
    const int top = key.first * kBlockCells;
    map->forEachCell(layer, {.left = left, .top = top, .right = left + kBlockCells, .bottom = top + kBlockCells}, place);
    std::size_t batches = 0;
    for (auto& [regionKey, region] : regions) {
        for (Run& run : region.runs) {
            if (!run.instances.empty()) {
                run.batch = renderer.createStaticBatch(run.texture, run.instances);
                run.instances = {};
                ++batches;
            }
        }
    }

    // The new regions take the place of the old ones of the block, which has none once its cells emptied.
    Block& block = cache.blocks.at(key);
    for (const RegionKey& held : block.regions) {
        cache.regions.erase(held);
    }

    block.regions.clear();
    for (const auto& [regionKey, region] : regions) {
        block.regions.push_back(regionKey);
    }

    block.batches = batches;
    block.waiting = false;
    cache.regions.merge(regions);
}

// The layers of an app that draws them one by one share the block of a frame, so the choice falls once all of them drew.
void TileMapRenderer2D::beginDraw(const Renderer2D& renderer) {
    followMap();
    if (drawnFrame != renderer.getFrame()) {
        drawnFrame = renderer.getFrame();
        ahead = std::exchange(found, {});
        baked = false;
    }
}

// The distance is the way from the edge of the view, so a view that walks finds what it walks toward first. The second block stands in for the first one, which this frame may still bake, and several views of one frame may find the same block.
void TileMapRenderer2D::findAhead(const tiled::Layer2D& layer, const Inherited& state, const LayerCache& cache, const math::Rect2D& visible, bool rows) {
    const math::Vec2 reach = visible.getSize() * kAhead;
    const math::Rect2D around = math::Rect2D::fromMinMax(visible.getMin() - reach, visible.getMax() + reach);
    for (const auto& [key, block] : cache.blocks) {
        if (!block.waiting || !block.bounds.intersects(around)) {
            continue;
        }

        const math::Vec2 gap = math::Vec2::max(math::Vec2::max(block.bounds.getMin() - visible.getMax(), visible.getMin() - block.bounds.getMax()), {});
        float distance = gap.getLengthSquared();
        for (std::optional<Ahead>& known : found) {
            if (known && known->layer == layer.id && known->rows == rows && known->key == key) {
                distance = std::min(distance, known->distance);
                known.reset();
            }
        }

        if (!found[0]) {
            std::swap(found[0], found[1]);
        }

        Ahead candidate{.layer = layer.id, .state = state, .key = key, .rows = rows, .distance = distance};
        if (!found[0] || distance < found[0]->distance) {
            found[1] = std::exchange(found[0], std::move(candidate));
        } else if (!found[1] || distance < found[1]->distance) {
            found[1] = std::move(candidate);
        }
    }
}

// Room stays for the blocks that views show, so a renderer near its bound bakes nothing that it would let go of again. The map may have changed since the frame before.
void TileMapRenderer2D::bakeAhead(Renderer2D& renderer) {
    if (baked || keptBatches > kMaxKeptBatches / 4 * 3) {
        return;
    }

    for (const std::optional<Ahead>& chosen : std::exchange(ahead, {})) {
        const tiled::Layer2D* layer = chosen ? map->findLayerById(chosen->layer) : nullptr;
        const auto cache = chosen ? caches.find({chosen->layer, chosen->rows}) : caches.end();
        if (layer == nullptr || cache == caches.end()) {
            continue;
        }

        const auto block = cache->second.blocks.find(chosen->key);
        if (block == cache->second.blocks.end() || !block->second.waiting) {
            continue;
        }

        bake(renderer, *layer, chosen->state, cache->second, chosen->key, chosen->rows);
        keptBatches += block->second.batches;
        baked = true;
        return;
    }
}

// The blocks that the last draw of each layer showed stay, so a view that needs more batches than the bound never bakes in every frame.
void TileMapRenderer2D::trim() {
    std::size_t kept = 0;
    std::vector<std::pair<Block*, LayerCache*>> unseen;
    for (auto& [layer, cache] : caches) {
        const bool rests = cache.drawn + kRestingDraws < draws;
        for (auto& [key, block] : cache.blocks) {
            kept += block.batches;
            if (block.batches > 0 && (rests || block.seen != cache.drawn)) {
                unseen.emplace_back(&block, &cache);
            }
        }
    }

    keptBatches = kept;
    if (kept <= kMaxKeptBatches) {
        return;
    }

    // A quarter of the room goes at once, so a view that moves on trims once in a while.
    std::ranges::sort(unseen, {}, [](const auto& entry) { return entry.first->seen; });
    for (const auto& [block, cache] : unseen) {
        if (keptBatches <= kMaxKeptBatches / 4 * 3) {
            return;
        }

        for (const RegionKey& held : block->regions) {
            cache->regions.erase(held);
        }

        keptBatches -= block->batches;
        block->regions.clear();
        block->batches = 0;
        block->waiting = true;
    }
}

void TileMapRenderer2D::drawTiles(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options) {
    LayerCache& cache = caches[{layer.id, options.ySort}];
    if (!cache.listed) {
        cache.offset = state.offset;
        if (!layer.infinite) {
            addWaiting(cache, {.right = layer.width, .bottom = layer.height});
        }

        for (const tiled::Layer2D::Chunk& chunk : layer.chunks) {
            addWaiting(cache, {.left = chunk.x, .top = chunk.y, .right = chunk.x + chunk.width, .bottom = chunk.y + chunk.height});
        }

        cache.listed = true;
    }

    // Baked batches hold the layer offsets, so only the map origin and the parallax move them at draw time.
    const math::Vec2 shift = state.origin + parallaxOffset(state, view);
    cache.drawn = ++draws;
    bool opened = false;
    for (auto& [key, block] : cache.blocks) {
        if (view.visible && !block.bounds.translated(shift).intersects(*view.visible)) {
            continue;
        }

        block.seen = draws;
        if (block.waiting) {
            bake(renderer, layer, state, cache, key, options.ySort);
            opened = true;
        }
    }

    if (opened) {
        baked = true;
        trim();
    } else if (view.visible) {
        findAhead(layer, state, cache, view.visible->translated(-shift), options.ySort);
    }

    for (const auto& [key, region] : cache.regions) {
        if (view.visible && !region.bounds.translated(shift).intersects(*view.visible)) {
            continue;
        }

        const float ground = region.ground + shift.y;
        for (const Run& run : region.runs) {
            if (run.batch.isValid()) {
                const float standing = run.batch.getBounds().getBottom() + shift.y;
                renderer.drawStatic(run.batch, {.order = options.ySort ? groundOrder(options.order, ground, standing) : options.order, .offset = shift});
                continue;
            }

            // Animated tiles may change texture from frame to frame when they come from an image collection.
            for (const AnimatedTile& animated : run.animated) {
                const std::uint32_t frame = animatedTileId(*animated.tile);
                SpriteInstance2D instance = animated.instance;
                instance.source = animated.tileset->getSource(frame);
                instance.position += shift;
                renderer.drawBatch(animated.tileset->getTexture(frame), std::span(&instance, 1), {.order = options.ySort ? groundOrder(options.order, ground, instance.position.y) : options.order});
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
            if (family == nullptr) {
                throw std::logic_error("Drawing Tiled text objects needs a font.");
            }

            const tiled::Object2D::Text& text = object->text;
            using HorizontalAlign = tiled::Object2D::HorizontalAlign;
            using VerticalAlign = tiled::Object2D::VerticalAlign;
            const text::Alignment align = text.horizontalAlign == HorizontalAlign::Center ? text::Alignment::Center : (text.horizontalAlign == HorizontalAlign::Right ? text::Alignment::Right : (text.horizontalAlign == HorizontalAlign::Justify ? text::Alignment::Fill : text::Alignment::Left));
            const float height = family->measure(text.text, {.size = text.pixelSize, .maxWidth = text.wrap ? object->size.x : 0.0F, .bold = text.bold, .italic = text.italic}).y;
            const float slack = object->size.y - height;
            const float down = text.verticalAlign == VerticalAlign::Center ? slack * 0.5F : (text.verticalAlign == VerticalAlign::Bottom ? slack : 0.0F);
            const float across = align == text::Alignment::Center ? object->size.x * 0.5F : (align == text::Alignment::Right ? object->size.x : 0.0F);
            const math::Vec2 origin = tiled::MapQuery2D::rotateAround(position + math::Vec2{across, down}, position, object->rotation);
            const DrawOrder2D order = options.ySort ? groundOrder(options.order, position.y + object->size.y, origin.y) : options.order;
            renderer.drawText(*family, text.text, origin, {.size = text.pixelSize, .color = fade(state.tint * text.color, object->opacity), .align = align, .maxWidth = text.wrap ? object->size.x : 0.0F, .anchor = {align == text::Alignment::Center ? 0.5F : (align == text::Alignment::Right ? 1.0F : 0.0F), 0.0F}, .rotation = object->rotation, .bold = text.bold, .italic = text.italic, .underline = text.underline, .strike = text.strikeout}, order);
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
            renderer.drawBatch(tileset.getTexture(localId), std::span(&instance, 1), {.order = options.ySort ? groundOrder(options.order, ground, instance.position.y) : options.order});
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

    renderer.drawBatch(layer.texture, imageCopies, {.order = order});
}

void TileMapRenderer2D::followMap() {
    if (map->getRevision() == revision) {
        return;
    }

    const std::optional<std::span<const tiled::Map2D::Change>> changes = map->getChangesSince(revision);
    revision = map->getRevision();
    tileReach = computeTileReach();
    if (!changes) {
        caches.clear();
        objectOrders.clear();
        return;
    }

    for (const tiled::Map2D::Change& change : *changes) {
        if (change.kind == tiled::Map2D::Change::Kind::Cells) {
            followCells(change);
            continue;
        }

        caches.erase({change.layer, false});
        caches.erase({change.layer, true});
        objectOrders.erase(change.layer);
    }
}

// Only the blocks of the changed cells bake again, in every cache of the layer that drew already.
void TileMapRenderer2D::followCells(const tiled::Map2D::Change& change) {
    for (const bool rows : {false, true}) {
        const auto cache = caches.find({change.layer, rows});
        if (cache != caches.end() && cache->second.listed) {
            addWaiting(cache->second, {.left = change.column, .top = change.row, .right = change.column + change.width, .bottom = change.row + change.height});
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
