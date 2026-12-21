#include "haylen/2d/physics/TileCollision2D.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/TileLayerCollision2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/tiled/MapQuery.hpp"

namespace haylen::physics2d {

TileCollision2D::TileCollision2D(PhysicsWorld2D& owner, std::shared_ptr<const tiled::Map2D> source) : world(owner), map(std::move(source)), revision(map->getRevision()) {
    // A layer that refuses its collision leaves no body of the layers before it in the world.
    try {
        buildAll();
    } catch (...) {
        destroyAll();
        throw;
    }

    hook = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [this](float) { update(); });
}

TileCollision2D::~TileCollision2D() {
    remove();
}

void TileCollision2D::remove() {
    world.removeStepHook(hook);
    hook = 0;
    destroyAll();
}

void TileCollision2D::addOutline(Body2D& body, const tiled::Object& object, std::span<const math::Vec2> points, const Shape::Options& options, std::vector<Shape>& shapes) {
    if (points.empty()) {
        return;
    }

    if (object.shape != tiled::Object::Shape::Polyline) {
        const std::vector<Shape> pieces = body.addPolygon(points, options);
        shapes.insert(shapes.end(), pieces.begin(), pieces.end());
        return;
    }

    for (std::size_t index = 1; index < points.size(); ++index) {
        shapes.push_back(body.addSegment(points[index - 1], points[index], options));
    }
}

Shape::Options TileCollision2D::shapeOptions(const tiled::Object& object, const CollisionFilter2D& filter) {
    Shape::Options options{.filter = filter, .sensor = object.properties.getBool("sensor", false)};
    if (object.properties.getBool("oneWay", false)) {
        options.oneWay = math::Vec2{0.0F, -1.0F};
    }

    return options;
}

CollisionFilter2D TileCollision2D::layerFilter(const tiled::Layer& layer) {
    CollisionFilter2D filter;
    filter.category = readCollisionBits(layer, "category", filter.category);
    filter.mask = readCollisionBits(layer, "mask", filter.mask);
    return filter;
}

std::uint64_t TileCollision2D::readCollisionBits(const tiled::Layer& layer, std::string_view name, std::uint64_t fallback) {
    const tiled::Property* property = layer.properties.find(name);
    if (property == nullptr) {
        return fallback;
    }

    if (!property->value.is_number_integer() || property->value < 0) {
        throw std::invalid_argument("The collision property \"" + std::string(name) + "\" of the Tiled layer \"" + layer.name + "\" needs an integer of at least 0.");
    }

    return property->value.get<std::uint64_t>();
}

bool TileCollision2D::isFullCell(const tiled::Object& object, math::Vec2 imageSize) noexcept {
    return object.shape == tiled::Object::Shape::Rectangle && object.rotation == 0.0F && object.position == math::Vec2{} && object.size == imageSize;
}

template <typename Visit> void TileCollision2D::forEachLayer(Visit&& visit) const {
    // clang-format off
    const auto walk = [&](const auto& self, const std::vector<tiled::Layer>& layers, math::Vec2 offset) -> void {
        for (const tiled::Layer& layer : layers) {
            const math::Vec2 origin = offset + layer.offset;
            visit(layer, origin);
            self(self, layer.layers, origin);
        }
    };
    // clang-format on
    walk(walk, map->layers, {});
}

std::vector<Body2D> TileCollision2D::getBodies() const {
    std::vector<Body2D> bodies;
    // clang-format off
    forEachLayer([&](const tiled::Layer& layer, math::Vec2) {
        if (const auto found = entries.find(layer.id); found != entries.end()) {
            bodies.push_back(found->second.body);
        }
    });
    // clang-format on
    return bodies;
}

void TileCollision2D::build(const tiled::Layer& layer, math::Vec2 origin) {
    if (layer.kind == tiled::Layer::Kind::Object) {
        const CollisionFilter2D filter = layerFilter(layer);
        const tiled::MapQuery query(*map);
        const bool wholeLayer = layer.type == "collision";
        Body2D body = world.createBody({.type = Body2D::Type::Static});
        std::vector<math::Vec2> points;
        std::vector<Shape> shapes;
        for (const tiled::Object& object : layer.objects) {
            if (wholeLayer || object.type == "collision") {
                query.getOutline(object, origin, points);
                addOutline(body, object, points, shapeOptions(object, filter), shapes);
            }
        }

        if (shapes.empty()) {
            body.destroy();
            return;
        }

        entries.insert_or_assign(layer.id, Entry{.body = body, .tiles = nullptr});
        return;
    }

    if (layer.kind != tiled::Layer::Kind::Tile || !layer.properties.getBool("collision", true)) {
        return;
    }

    const CollisionFilter2D filter = layerFilter(layer);
    auto tiles = std::make_unique<TileLayerCollision2D>(world.createBody({.type = Body2D::Type::Static}), layer.id, origin, map->tileSize, filter);
    map->forEachCell(layer, [&](int column, int row, std::uint32_t gid) { fillCell(*tiles, column, row, gid); });
    tiles->update();
    const Body2D body = tiles->getBody();
    entries.insert_or_assign(layer.id, Entry{.body = body, .tiles = std::move(tiles)});
}

void TileCollision2D::buildAll() {
    forEachLayer([this](const tiled::Layer& layer, math::Vec2 origin) { build(layer, origin); });
}

void TileCollision2D::destroyLayer(std::uint32_t id) {
    const auto found = entries.find(id);
    if (found == entries.end()) {
        return;
    }

    found->second.body.destroy();
    entries.erase(found);
}

void TileCollision2D::destroyAll() {
    for (auto& [id, entry] : entries) {
        entry.body.destroy();
    }

    entries.clear();
}

void TileCollision2D::rebuildLayer(std::uint32_t id) {
    destroyLayer(id);
    // clang-format off
    forEachLayer([&](const tiled::Layer& layer, math::Vec2 origin) {
        if (layer.id == id) {
            build(layer, origin);
        }
    });
    // clang-format on
}

void TileCollision2D::traceCells(const tiled::Map2D::Change& change) {
    const auto found = entries.find(change.layer);
    const tiled::Layer* layer = map->findLayerById(change.layer);
    if (found == entries.end() || found->second.tiles == nullptr || layer == nullptr) {
        return;
    }

    TileLayerCollision2D& tiles = *found->second.tiles;
    for (int row = change.row; row < change.row + change.height; ++row) {
        for (int column = change.column; column < change.column + change.width; ++column) {
            fillCell(tiles, column, row, layer->getGid(column, row));
        }
    }

    tiles.update();
}

// Collision whose world was destroyed has nothing left to follow.
void TileCollision2D::update() {
    if (!isValid() || world.isDestroyed() || map->getRevision() == revision) {
        return;
    }

    const std::optional<std::span<const tiled::Map2D::Change>> changes = map->getChangesSince(revision);
    revision = map->getRevision();
    if (!changes) {
        destroyAll();
        buildAll();
        return;
    }

    for (const tiled::Map2D::Change& change : *changes) {
        switch (change.kind) {
        case tiled::Map2D::Change::Kind::Cells:
            traceCells(change);
            break;
        case tiled::Map2D::Change::Kind::Layer:
            rebuildLayer(change.layer);
            break;
        case tiled::Map2D::Change::Kind::Removed:
            destroyLayer(change.layer);
            break;
        }
    }
}

void TileCollision2D::fillCell(TileLayerCollision2D& tiles, int column, int row, std::uint32_t gid) const {
    TileLayerCollision2D::Cell cell;
    const tiled::Map2D::TilesetReference* reference = map->findTileset(gid);
    const tiled::Tileset* tileset = reference != nullptr ? reference->tileset.get() : nullptr;
    const std::uint32_t localId = reference != nullptr ? tiled::Map2D::tileId(gid) - reference->firstGid : 0;
    const tiled::Tile* tile = tileset != nullptr ? tileset->findTile(localId) : nullptr;
    if (tile == nullptr || tile->collision.empty()) {
        tiles.setCell(column, row, std::move(cell));
        return;
    }

    // Collision shapes are drawn in the pixels of the tile image and scale with it when the tileset draws its tiles at the size of the grid.
    const tiled::Map2D::PlacedTile placed = map->placeTile(*tileset, localId, gid, map->getCellAnchor(column, row) + tiles.getOrigin());
    const math::Vec2 topLeft = placed.center - placed.size * 0.5F;
    const bool merging = map->orientation == tiled::Map2D::Orientation::Orthogonal;
    const tiled::MapQuery query(*map);
    Body2D body = tiles.getBody();
    std::vector<math::Vec2> points;
    for (const tiled::Object& object : tile->collision) {
        const Shape::Options options = shapeOptions(object, tiles.getFilter());
        const bool solid = merging && object.shape != tiled::Object::Shape::Polyline && !options.sensor && !options.oneWay;
        if (solid && placed.size == map->tileSize && tileset->tileOffset.isZero() && isFullCell(object, placed.source.getSize())) {
            cell.full = true;
            continue;
        }

        query.traceOutline(object, points);
        for (math::Vec2& point : points) {
            point = topLeft + tiled::Map2D::flipInTile(point * placed.scale, placed.imageSize, gid);
        }

        if (solid && points.size() >= 3) {
            cell.outlines.push_back(points);
            continue;
        }

        addOutline(body, object, points, options, cell.shapes);
    }

    tiles.setCell(column, row, std::move(cell));
}

} // namespace haylen::physics2d
