#include "3d/terrain/TileMapColliders3D.hpp"

#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/3d/physics/Backend.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::terrain3d {

TileMapColliders3D::~TileMapColliders3D() {
    clear();
}

void TileMapColliders3D::destroy(Block& block) const noexcept {
    for (auto& [material, body] : block.bodies) {
        if (body.isValid()) {
            body.destroy();
        }
    }

    block.bodies.clear();
}

void TileMapColliders3D::clear() noexcept {
    for (auto& [place, block] : blocks) {
        destroy(block);
    }

    blocks.clear();
    shapes.clear();
    placement.reset();
    heldCells = 0;
}

void TileMapColliders3D::leave(bool wakes) {
    if (wakes) {
        for (const auto& [place, block] : blocks) {
            wake(place);
        }
    }

    clear();
}

std::vector<physics3d::Body> TileMapColliders3D::getBodies() const {
    std::vector<physics3d::Body> bodies;
    for (const auto& [place, block] : blocks) {
        for (const auto& [material, body] : block.bodies) {
            if (body.isValid()) {
                bodies.push_back(body);
            }
        }
    }

    return bodies;
}

std::optional<TileMapColliders3D::Placement> TileMapColliders3D::findPlacement() const {
    if (!map->getTransform().isInvertible()) {
        return std::nullopt;
    }

    const math::Mat4::Decomposition parts = map->getTransform().decompose();
    const math::Vec3 held = placement ? placement->scale : math::Vec3{1.0F, 1.0F, 1.0F};
    const bool same = math::Vec3::distanceSquared(parts.scale, held) <= kScaleTolerance * kScaleTolerance;
    return Placement{.position = parts.translation, .rotation = parts.rotation, .scale = same ? held : parts.scale};
}

void TileMapColliders3D::update(const std::shared_ptr<physics3d::World>& world, const std::shared_ptr<const TileMap3D>& value, bool enabled) {
    if (world != attached || value != map) {
        leave(world == attached);
        attached = world;
        map = value;
    }
    if (!attached || !map) {
        return;
    }

    const std::optional<Placement> wanted = findPlacement();
    if (!wanted) {
        leave(true);
        return;
    }
    if (heldTileset != map->getTileset() || heldTiles != map->getTileset()->getRevision()) {
        shapes.clear();
        heldCells = 0;
        heldTileset = map->getTileset();
        heldTiles = map->getTileset()->getRevision();
        for (auto& [place, block] : blocks) {
            block.revision = 0;
        }
    }
    if (placement != wanted) {
        follow(*wanted);
    }

    if (heldCells != map->getRevision()) {
        const std::map<TileMap3D::ChunkPlace, TileMap3D::Chunk>& chunks = map->getChunks();
        for (auto held = blocks.begin(); held != blocks.end();) {
            if (chunks.contains(held->first)) {
                ++held;
                continue;
            }

            wake(held->first);
            destroy(held->second);
            held = blocks.erase(held);
        }

        // A chunk whose shape the physics refuses raises its failure once and keeps the bodies that it had, while the chunks after it take their turn in the next frame.
        for (const auto& [place, chunk] : chunks) {
            Block& block = blocks[place];
            if (block.revision != chunk.getRevision()) {
                block.revision = chunk.getRevision();
                build(place, block, enabled);
            }
        }

        heldCells = map->getRevision();
    }

    for (auto& [place, block] : blocks) {
        for (auto& [material, body] : block.bodies) {
            if (body.isValid() && body.isEnabled() != enabled) {
                body.setEnabled(enabled);
                wake(place);
            }
        }
    }
}

void TileMapColliders3D::follow(const Placement& value) {
    if (placement && placement->scale != value.scale) {
        heldCells = 0;
        for (auto& [place, block] : blocks) {
            block.revision = 0;
        }
    }

    placement = value;
    for (auto& [place, block] : blocks) {
        for (auto& [material, body] : block.bodies) {
            if (!body.isValid()) {
                continue;
            }

            const math::Box3D before = body.getBounds();
            body.setTransform(getTransform(place));
            wake(before);
        }

        wake(place);
    }
}

physics3d::Body::Transform TileMapColliders3D::getTransform(const TileMap3D::ChunkPlace& place) const {
    return {.position = map->getTransform().apply(map->getCorner(place)), .rotation = placement->rotation};
}

void TileMapColliders3D::wake(const TileMap3D::ChunkPlace& place) const {
    const math::Vec3 corner = map->getCorner(place);
    const math::Vec3 size = map->getCellSize() * static_cast<float>(TileMap3D::kChunkCells);
    wake(math::Box3D{corner, corner + size}.transformed(map->getTransform()));
}

void TileMapColliders3D::wake(const math::Box3D& box) const {
    std::vector<physics3d::Body> bodies;
    attached->queryBox(box.expanded(kWakeMargin), bodies);
    for (physics3d::Body& body : bodies) {
        if (body.getType() == physics3d::Body::Type::Dynamic) {
            body.setAwake(true);
        }
    }
}

// The hull and the triangles lie in the space of the tile, and a box has its center there.
const TileMapColliders3D::TileShape& TileMapColliders3D::getShape(std::int32_t number) {
    const auto found = shapes.find(number);
    if (found != shapes.end()) {
        return found->second;
    }

    const Tileset3D& tileset = *map->getTileset();
    const Tileset3D::Tile& tile = tileset.getTile(number);
    TileShape made;
    try {
        switch (tile.collider) {
        case Tileset3D::Collider::None:
            break;
        case Tileset3D::Collider::Box: {
            const math::Box3D box = tileset.getColliderBox(number);
            made.shape = attached->getBackend().createShape({.geometry = physics3d::CollisionShape3D::Box{.size = box.getSize(), .convexRadius = 0.0F}});
            made.center = box.getCenter();
            break;
        }
        case Tileset3D::Collider::Hull:
            made.shape = attached->getBackend().createShape({.geometry = physics3d::CollisionShape3D::ConvexHull{.points = tileset.getColliderSurface(number).positions}});
            break;
        case Tileset3D::Collider::Mesh: {
            Tileset3D::Surface surface = tileset.getColliderSurface(number);
            physics3d::CollisionShape3D::Mesh mesh{.indices = std::move(surface.indices)};
            mesh.positions.reserve(surface.positions.size() * 3);
            for (const math::Vec3 position : surface.positions) {
                mesh.positions.insert(mesh.positions.end(), {position.x, position.y, position.z});
            }

            made.shape = attached->getBackend().createShape({.geometry = std::move(mesh)});
            break;
        }
        }
    } catch (const std::invalid_argument& error) {
        const std::string_view hint = tile.collider == Tileset3D::Collider::Mesh ? "" : " A flat tile has neither a box nor a hull, so it collides as a \"mesh\".";
        throw std::invalid_argument(std::format("The collider of the tile \"{}\" does not build. {}{}", tile.name, error.what(), hint));
    }

    return shapes.emplace(number, std::move(made)).first->second;
}

void TileMapColliders3D::build(const TileMap3D::ChunkPlace& place, Block& block, bool enabled) {
    const Tileset3D& tileset = *map->getTileset();
    const math::Vec3 corner = map->getCorner(place);
    std::map<Material, std::vector<physics3d::CollisionShape3D::Child>> children;
    for (const TileMap3D::Entry& entry : map->getEntries(place)) {
        const TileShape& shape = getShape(entry.tile.tile);
        if (shape.shape) {
            const Tileset3D::Tile& tile = tileset.getTile(entry.tile.tile);
            const math::Vec3 position = map->getPlacement(entry.cell, entry.tile.orientation).apply(shape.center) - corner;
            children[{tile.friction, tile.restitution}].push_back({.shape = shape.shape, .position = position, .rotation = entry.tile.orientation.toRotation()});
        }
    }

    for (auto held = block.bodies.begin(); held != block.bodies.end();) {
        if (children.contains(held->first)) {
            ++held;
            continue;
        }

        if (held->second.isValid()) {
            held->second.destroy();
        }
        held = block.bodies.erase(held);
    }

    const physics3d::Body::Transform transform = getTransform(place);
    for (auto& [material, parts] : children) {
        std::shared_ptr<const physics3d::CollisionShape3D> shape = attached->getBackend().createShape({.geometry = physics3d::CollisionShape3D::StaticCompound{.children = std::move(parts)}});
        if (placement->scale != math::Vec3{1.0F, 1.0F, 1.0F}) {
            shape = attached->getBackend().createShape({.geometry = physics3d::CollisionShape3D::Scaled{.shape = std::move(shape), .scale = placement->scale}});
        }

        const auto held = block.bodies.find(material);
        if (held != block.bodies.end() && held->second.isValid()) {
            held->second.setShape(std::move(shape));
            held->second.setTransform(transform);
            continue;
        }

        block.bodies[material] = attached->addBody({.type = physics3d::Body::Type::Static, .shape = std::move(shape), .position = transform.position, .rotation = transform.rotation, .friction = material.first, .restitution = material.second, .enhancedInternalEdgeRemoval = true, .enabled = enabled});
    }

    wake(place);
}

} // namespace haylen::terrain3d
