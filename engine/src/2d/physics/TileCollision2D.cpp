#include "haylen/2d/physics/TileCollision2D.hpp"

#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/TileLayerCollision2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"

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
    destroyed = true;
    hook.disconnect();
    destroyAll();
}

void TileCollision2D::addOutline(const tiled::Object2D& object, std::span<const math::Vec2> points, std::vector<CollisionShape2D::Child>& children) {
    if (points.empty()) {
        return;
    }

    try {
        addShapes(object, points, children);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The collision object " + std::to_string(object.id) + " of the Tiled map has no usable shape. " + error.what());
    }
}

void TileCollision2D::addShapes(const tiled::Object2D& object, std::span<const math::Vec2> points, std::vector<CollisionShape2D::Child>& children) {
    const CollisionShape2D::Child settings = readChild(object);
    if (object.shape != tiled::Object2D::Shape::Polyline) {
        CollisionShape2D::Child& child = children.emplace_back(settings);
        child.shape = CollisionShape2D::make(CollisionShape2D::Polygon{.points = {points.begin(), points.end()}});
        return;
    }

    for (std::size_t index = 1; index < points.size(); ++index) {
        CollisionShape2D::Child& child = children.emplace_back(settings);
        child.shape = CollisionShape2D::make(CollisionShape2D::Segment{.first = points[index - 1], .second = points[index]});
    }
}

CollisionShape2D::Child TileCollision2D::readChild(const tiled::Object2D& object) {
    CollisionShape2D::Child child;
    if (object.properties.getBool("sensor", false)) {
        child.sensor = true;
    }

    if (object.properties.getBool("oneWay", false)) {
        child.material = PhysicsMaterial2D{.oneWay = math::Vec2{0.0F, -1.0F}};
    }

    return child;
}

CollisionFilter2D TileCollision2D::layerFilter(const tiled::Layer2D& layer) {
    CollisionFilter2D filter;
    filter.category = readCollisionBits(layer, "category", filter.category);
    filter.mask = readCollisionBits(layer, "mask", filter.mask);
    return filter;
}

std::uint32_t TileCollision2D::readCollisionBits(const tiled::Layer2D& layer, std::string_view name, std::uint32_t fallback) {
    const tiled::Property2D* property = layer.properties.find(name);
    if (property == nullptr) {
        return fallback;
    }

    if (!property->value.is_number_integer() || property->value < 0 || property->value > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("The collision property \"" + std::string(name) + "\" of the Tiled layer \"" + layer.name + "\" needs a whole number of 32 bits, from 0 to 4294967295.");
    }

    return property->value.get<std::uint32_t>();
}

bool TileCollision2D::isFullCell(const tiled::Object2D& object, math::Vec2 imageSize) noexcept {
    return object.shape == tiled::Object2D::Shape::Rectangle && object.rotation == 0.0F && object.position == math::Vec2{} && object.size == imageSize;
}

template <typename Visit> void TileCollision2D::forEachLayer(Visit&& visit) const {
    // clang-format off
    const auto walk = [&](const auto& self, const std::vector<tiled::Layer2D>& layers, math::Vec2 offset) -> void {
        for (const tiled::Layer2D& layer : layers) {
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
    forEachLayer([&](const tiled::Layer2D& layer, math::Vec2) {
        if (const auto found = entries.find(layer.id); found != entries.end() && found->second.body.isValid()) {
            bodies.push_back(found->second.body);
        }
    });
    // clang-format on
    return bodies;
}

void TileCollision2D::build(const tiled::Layer2D& layer, math::Vec2 origin) {
    if (layer.kind == tiled::Layer2D::Kind::Object) {
        const CollisionFilter2D filter = layerFilter(layer);
        const tiled::MapQuery2D query(*map);
        const bool wholeLayer = layer.type == "collision";
        std::vector<math::Vec2> points;
        std::vector<CollisionShape2D::Child> children;
        for (const tiled::Object2D& object : layer.objects) {
            if (wholeLayer || object.type == "collision") {
                query.getOutline(object, origin, points);
                addOutline(object, points, children);
            }
        }

        if (children.empty()) {
            return;
        }

        const Body2D body = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Compound{.children = std::move(children)}), .filter = filter});
        entries.insert_or_assign(layer.id, Entry{.body = body, .tiles = nullptr});
        return;
    }

    if (layer.kind != tiled::Layer2D::Kind::Tile || !layer.properties.getBool("collision", true)) {
        return;
    }

    const CollisionFilter2D filter = layerFilter(layer);
    auto tiles = std::make_unique<TileLayerCollision2D>(world.addBody({.type = Body2D::Type::Static, .filter = filter}), layer.id, TileLattice2D(*map, origin));
    map->forEachCell(layer, [&](int column, int row, std::uint32_t gid) { fillCell(*tiles, column, row, gid); });
    tiles->update();
    const Body2D body = tiles->getBody();
    entries.insert_or_assign(layer.id, Entry{.body = body, .tiles = std::move(tiles)});
}

void TileCollision2D::buildAll() {
    // clang-format off
    forEachLayer([this](const tiled::Layer2D& layer, math::Vec2 origin) {
        if (!isTakenAway(layer.id)) {
            build(layer, origin);
        }
    });
    // clang-format on
}

bool TileCollision2D::isTakenAway(std::uint32_t id) const {
    const auto found = entries.find(id);
    return found != entries.end() && !found->second.body.isValid();
}

void TileCollision2D::destroyLayer(std::uint32_t id) {
    const auto found = entries.find(id);
    if (found == entries.end()) {
        return;
    }

    found->second.body.remove();
    entries.erase(found);
}

void TileCollision2D::destroyAll() {
    for (auto& [id, entry] : entries) {
        entry.body.remove();
    }

    entries.clear();
}

void TileCollision2D::rebuildLayer(std::uint32_t id) {
    if (isTakenAway(id)) {
        return;
    }

    destroyLayer(id);
    // clang-format off
    forEachLayer([&](const tiled::Layer2D& layer, math::Vec2 origin) {
        if (layer.id == id) {
            build(layer, origin);
        }
    });
    // clang-format on
}

void TileCollision2D::fillCells(const tiled::Map2D::Change& change) {
    const auto found = entries.find(change.layer);
    const tiled::Layer2D* layer = map->findLayerById(change.layer);
    if (found == entries.end() || found->second.tiles == nullptr || !found->second.body.isValid() || layer == nullptr) {
        return;
    }

    TileLayerCollision2D& tiles = *found->second.tiles;
    for (int row = change.row; row < change.row + change.height; ++row) {
        for (int column = change.column; column < change.column + change.width; ++column) {
            fillCell(tiles, column, row, layer->getGid(column, row));
        }
    }
}

// Collision whose world was destroyed has nothing left to follow.
void TileCollision2D::update() {
    if (!isValid() || world.isDestroyed() || map->getRevision() == revision) {
        return;
    }

    const std::optional<std::span<const tiled::Map2D::Change>> changes = map->getChangesSince(revision);
    revision = map->getRevision();
    if (!changes) {
        // clang-format off
        std::erase_if(entries, [](auto& item) {
            const bool followed = item.second.body.isValid();
            item.second.body.remove();
            return followed;
        });
        // clang-format on
        buildAll();
        return;
    }

    for (const tiled::Map2D::Change& change : *changes) {
        switch (change.kind) {
        case tiled::Map2D::Change::Kind::Cells:
            fillCells(change);
            break;
        case tiled::Map2D::Change::Kind::Layer:
            rebuildLayer(change.layer);
            break;
        case tiled::Map2D::Change::Kind::Removed:
            destroyLayer(change.layer);
            break;
        }
    }

    // A layer traces each block once however many of its cells changed, such as those that an explosion takes.
    for (auto& [id, entry] : entries) {
        if (entry.tiles && entry.body.isValid()) {
            entry.tiles->update();
        }
    }
}

void TileCollision2D::fillCell(TileLayerCollision2D& tiles, int column, int row, std::uint32_t gid) const {
    TileLayerCollision2D::Cell cell;
    const tiled::Map2D::TilesetReference* reference = map->findTileset(gid);
    const tiled::Tileset2D* tileset = reference != nullptr ? reference->tileset.get() : nullptr;
    const std::uint32_t localId = reference != nullptr ? tiled::Map2D::tileId(gid) - reference->firstGid : 0;
    const tiled::Tile2D* tile = tileset != nullptr ? tileset->findTile(localId) : nullptr;
    if (tile == nullptr || tile->collision.empty()) {
        tiles.setCell(column, row, std::move(cell));
        return;
    }

    // Collision shapes are drawn in the pixels of the tile image and scale with it when the tileset draws its tiles at the size of the grid.
    const tiled::Map2D::PlacedTile placed = map->placeTile(*tileset, localId, gid, map->getCellAnchor(column, row) + tiles.getLattice().getOrigin());
    // Most solid tiles are rectangles that fill the cells of an orthogonal map, which need no outline to tell.
    const bool straight = map->orientation == tiled::Map2D::Orientation::Orthogonal && placed.size == map->tileSize && tileset->tileOffset.isZero();
    const tiled::MapQuery2D query(*map);
    std::vector<math::Vec2> points;
    for (const tiled::Object2D& object : tile->collision) {
        const CollisionShape2D::Child settings = readChild(object);
        const bool solid = object.shape != tiled::Object2D::Shape::Polyline && !settings.sensor && !settings.material;
        if (solid && straight && isFullCell(object, placed.source.getSize())) {
            cell.full = true;
            continue;
        }

        query.traceOutline(object, points);
        for (math::Vec2& point : points) {
            point = placed.toMap(point);
        }

        if (solid && tiles.getLattice().isWhole(column, row, points)) {
            cell.full = true;
            continue;
        }

        if (solid && points.size() >= 3) {
            cell.outlines.push_back(points);
            continue;
        }

        addOutline(object, points, cell.parts);
    }

    tiles.setCell(column, row, std::move(cell));
}

} // namespace haylen::physics2d
