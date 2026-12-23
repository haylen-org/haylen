#include "3d/terrain/TerrainSource3D.hpp"

#include <bit>
#include <utility>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::terrain3d {

TerrainSource3D::TerrainSource3D(std::shared_ptr<Terrain3D> value) noexcept : terrain(std::move(value)), single{.terrain = terrain.get()} {}

TerrainSource3D::TerrainSource3D(std::shared_ptr<TerrainTiles3D> value) noexcept : grid(std::move(value)) {}

std::span<const TerrainLod3D::Tile> TerrainSource3D::getTiles() const noexcept {
    if (grid) {
        return grid->getTiles();
    }

    return terrain ? std::span(&single, 1) : std::span<const TerrainLod3D::Tile>();
}

std::shared_ptr<Terrain3D> TerrainSource3D::share(const TerrainLod3D::Tile& tile) const noexcept {
    return grid ? grid->share({.column = tile.column, .row = tile.row}) : terrain;
}

void TerrainSource3D::setPosition(math::Vec3 value) {
    if (terrain && terrain->getOptions().position != value) {
        terrain->setPosition(value);
    }
    if (grid && grid->getOptions().tile.position != value) {
        grid->setPosition(value);
    }
}

std::optional<math::RayHit3D> TerrainSource3D::raycast(const math::Ray3D& ray) const noexcept {
    if (grid) {
        return grid->raycast(ray);
    }

    return terrain ? terrain->raycast(ray) : std::nullopt;
}

TerrainSource3D TerrainSource3D::clone() const {
    if (grid) {
        return TerrainSource3D(grid->clone());
    }

    return terrain ? TerrainSource3D(std::make_shared<Terrain3D>(*terrain)) : TerrainSource3D();
}

std::uint64_t TerrainSource3D::getSignature() const noexcept {
    core::Fnv1a<std::uint64_t> signature;
    for (const TerrainLod3D::Tile& tile : getTiles()) {
        const math::Vec3 position = tile.terrain->getOptions().position;
        signature.mix(static_cast<std::uint64_t>(std::bit_cast<std::uintptr_t>(tile.terrain)));
        signature.mix(static_cast<std::uint64_t>(tile.terrain->getShapeRevision()));
        for (const float number : {position.x, position.y, position.z}) {
            signature.mix(static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(number)));
        }
    }

    return signature.getValue();
}

} // namespace haylen::terrain3d
