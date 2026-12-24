#include "3d/terrain/TerrainGround3D.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/3d/physics/Backend.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::terrain3d {

TerrainGround3D::~TerrainGround3D() {
    clear();
}

void TerrainGround3D::clear() noexcept {
    for (const std::shared_ptr<Slab>& slab : slabs) {
        if (slab->body.isValid()) {
            slab->body.destroy();
        }
    }

    slabs.clear();
}

void TerrainGround3D::setMaterial(float frictionValue, float restitutionValue) {
    friction = frictionValue;
    restitution = restitutionValue;
    for (const std::shared_ptr<Slab>& slab : slabs) {
        if (slab->body.isValid()) {
            slab->body.setFriction(friction);
            slab->body.setRestitution(restitution);
        }
    }
}

bool TerrainGround3D::isBuilding() const noexcept {
    return std::ranges::any_of(slabs, [](const std::shared_ptr<Slab>& slab) { return slab->building || slab->built; });
}

std::vector<physics3d::Body> TerrainGround3D::getBodies() const {
    std::vector<physics3d::Body> bodies;
    for (const std::shared_ptr<Slab>& slab : slabs) {
        if (slab->body.isValid()) {
            bodies.push_back(slab->body);
        }
    }

    return bodies;
}

// The body stands at the position of its terrain, so the shape holds the samples from the origin and stays as the terrain moves.
physics3d::CollisionShape3D::Settings TerrainGround3D::makeSettings(const Terrain3D& terrain) {
    physics3d::CollisionShape3D::HeightField field = terrain.toHeightField();
    field.offset = {};
    return {.geometry = std::move(field)};
}

void TerrainGround3D::update(const std::shared_ptr<physics3d::World>& world, const TerrainSource3D& source, bool enabled) {
    if (world != attached) {
        clear();
        attached = world;
    }
    if (!attached) {
        return;
    }

    const std::span<const TerrainLod3D::Tile> tiles = source.getTiles();
    // clang-format off
    std::erase_if(slabs, [tiles](const std::shared_ptr<Slab>& slab) {
        const bool gone = std::ranges::find(tiles, slab->terrain.get(), &TerrainLod3D::Tile::terrain) == tiles.end();
        if (gone && slab->body.isValid()) {
            slab->body.destroy();
        }

        return gone;
    });
    // clang-format on

    const bool first = slabs.empty();
    for (const TerrainLod3D::Tile& tile : tiles) {
        if (std::ranges::none_of(slabs, [&tile](const std::shared_ptr<Slab>& slab) { return slab->terrain.get() == tile.terrain; })) {
            slabs.push_back(std::make_shared<Slab>(Slab{.terrain = source.share(tile)}));
        }
    }

    for (const std::shared_ptr<Slab>& slab : slabs) {
        if (first) {
            slab->revision = slab->terrain->getShapeRevision();
            slab->built = attached->getBackend().createShape(makeSettings(*slab->terrain));
        }
        if (slab->built) {
            place(*slab, enabled);
        }
        if (!slab->building && slab->revision != slab->terrain->getShapeRevision()) {
            build(slab);
        }
        if (!slab->body.isValid()) {
            continue;
        }

        const math::Vec3 position = slab->terrain->getOptions().position;
        if (slab->position != position) {
            slab->body.setPosition(position);
            slab->position = position;
        }
        if (slab->body.isEnabled() != enabled) {
            slab->body.setEnabled(enabled);
        }
    }
}

void TerrainGround3D::place(Slab& slab, bool enabled) {
    const std::shared_ptr<const physics3d::CollisionShape3D> shape = std::exchange(slab.built, nullptr);
    if (slab.body.isValid()) {
        slab.body.setShape(shape);
        wake(slab);
    } else {
        slab.position = slab.terrain->getOptions().position;
        slab.body = attached->addBody({.type = physics3d::Body::Type::Static, .shape = shape, .position = slab.position, .friction = friction, .restitution = restitution, .enabled = enabled});
    }

    slab.held = slab.revision;
}

void TerrainGround3D::wake(const Slab& slab) const {
    const Terrain3D& terrain = *slab.terrain;
    const int level = std::max(terrain.getLevelCount() - kWakeLevels, 0);
    const int side = terrain.getChunksPerSide(level);
    std::vector<physics3d::Body> bodies;
    for (int row = 0; row < side; ++row) {
        for (int column = 0; column < side; ++column) {
            if (terrain.getRange(level, column, row).revision <= slab.held) {
                continue;
            }

            attached->queryBox(findChange(slab, level, column, row), bodies);
            for (physics3d::Body& body : bodies) {
                if (body.getType() == physics3d::Body::Type::Dynamic) {
                    body.setAwake(true);
                }
            }
        }
    }
}

math::Box3D TerrainGround3D::findChange(const Slab& slab, int level, int column, int row) {
    const Terrain3D& terrain = *slab.terrain;
    const int inside = 1 << level;
    int firstColumn = (column + 1) * inside;
    int firstRow = (row + 1) * inside;
    int lastColumn = column * inside;
    int lastRow = row * inside;
    for (int r = row * inside; r < (row + 1) * inside; ++r) {
        for (int c = column * inside; c < (column + 1) * inside; ++c) {
            if (terrain.getRange(0, c, r).revision > slab.held) {
                firstColumn = std::min(firstColumn, c);
                firstRow = std::min(firstRow, r);
                lastColumn = std::max(lastColumn, c + 1);
                lastRow = std::max(lastRow, r + 1);
            }
        }
    }

    const float across = static_cast<float>(terrain.getOptions().chunkCells) * terrain.getSpacing();
    const math::Vec3 lowest{static_cast<float>(firstColumn) * across, -Terrain3D::kMaxHeight, static_cast<float>(firstRow) * across};
    const math::Vec3 highest{static_cast<float>(lastColumn) * across, Terrain3D::kMaxHeight, static_cast<float>(lastRow) * across};
    return {slab.position + lowest, slab.position + highest};
}

// One shape of a tile builds at a time, and an edit that comes while it builds starts the next one once it is there.
void TerrainGround3D::build(const std::shared_ptr<Slab>& slab) const {
    slab->building = true;
    slab->revision = slab->terrain->getShapeRevision();
    // clang-format off
    physics.createShapeAsync(makeSettings(*slab->terrain), attached->getBackend(), [held = std::weak_ptr<Slab>(slab)](core::JobSystem::Result<std::shared_ptr<const physics3d::CollisionShape3D>> result) {
        const std::shared_ptr<Slab> waiting = held.lock();
        if (!waiting) {
            return;
        }

        waiting->building = false;
        if (!result.isOk()) {
            throw std::runtime_error(result.error);
        }

        waiting->built = std::move(*result.value);
    });
    // clang-format on
}

} // namespace haylen::terrain3d
