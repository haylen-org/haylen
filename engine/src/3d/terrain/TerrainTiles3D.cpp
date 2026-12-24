#include "haylen/3d/terrain/TerrainTiles3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::terrain3d {

TerrainTiles3D::TerrainTiles3D(const Options& value) : options(value) {
    Terrain3D::check(options.tile);
    if (!(options.loadRadius >= 0.0F) || !std::isfinite(options.unloadRadius) || options.unloadRadius < options.loadRadius) {
        throw std::invalid_argument("The \"loadRadius\" of terrain tiles is a finite number of meters from 0 on, and their \"unloadRadius\" is at least as large.");
    }

    const double across = std::ceil(2.0 * static_cast<double>(options.unloadRadius) / static_cast<double>(options.tile.size)) + 2.0;
    if (across * across > static_cast<double>(kMaxTiles)) {
        throw std::invalid_argument(std::format("Terrain tiles keep at most {} tiles around the viewer, so the \"unloadRadius\" of tiles of {} meters reaches too far.", kMaxTiles, options.tile.size));
    }
}

std::shared_ptr<TerrainTiles3D> TerrainTiles3D::clone() const {
    auto copied = std::make_shared<TerrainTiles3D>(options);
    for (const Slot& slot : slots) {
        copied->slots.push_back({.key = slot.key, .terrain = std::make_shared<Terrain3D>(*slot.terrain)});
    }

    copied->refreshTiles();
    return copied;
}

void TerrainTiles3D::setPosition(math::Vec3 value) {
    Terrain3D::Options moved = options.tile;
    moved.position = value;
    Terrain3D::check(moved);

    options.tile = moved;
    for (const Slot& slot : slots) {
        slot.terrain->setPosition(getPlace(slot.key));
    }
}

Terrain3D::Options TerrainTiles3D::makeTileOptions(Key key) noexcept {
    Terrain3D::Options tile = options.tile;
    tile.position = getPlace(key);
    if (const auto wanted = std::ranges::find(waiting, key, &Waiting::key); wanted != waiting.end()) {
        wanted->place = tile.position;
    }

    return tile;
}

math::Vec3 TerrainTiles3D::getPlace(Key key) const noexcept {
    return options.tile.position + math::Vec3{static_cast<float>(key.column) * options.tile.size, 0.0F, static_cast<float>(key.row) * options.tile.size};
}

// The distance on x and z from the viewer to the square of a tile.
float TerrainTiles3D::getDistance(Key key, math::Vec3 viewer) const noexcept {
    const math::Vec3 corner = getPlace(key);
    const float x = std::clamp(viewer.x, corner.x, corner.x + options.tile.size) - viewer.x;
    const float z = std::clamp(viewer.z, corner.z, corner.z + options.tile.size) - viewer.z;
    return std::sqrt(x * x + z * z);
}

const TerrainTiles3D::Changes& TerrainTiles3D::update(math::Vec3 viewer) {
    const float size = options.tile.size;
    const math::Vec3 origin = options.tile.position;
    const auto reach = static_cast<float>(kMaxPlace);
    if (!viewer.isFinite() || std::fabs((viewer.x - origin.x) / size) > reach || std::fabs((viewer.z - origin.z) / size) > reach) {
        throw std::invalid_argument(std::format("The viewer of terrain tiles must be a finite point within {} tiles of their position.", kMaxPlace));
    }

    changes.wanted.clear();
    changes.released.clear();
    for (std::size_t index = slots.size(); index-- > 0;) {
        if (getDistance(slots[index].key, viewer) > options.unloadRadius) {
            changes.released.push_back(slots[index].key);
            slots.erase(slots.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }
    for (std::size_t index = waiting.size(); index-- > 0;) {
        if (getDistance(waiting[index].key, viewer) > options.unloadRadius) {
            changes.released.push_back(waiting[index].key);
            waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }

    const auto firstColumn = static_cast<int>(std::floor((viewer.x - options.loadRadius - origin.x) / size));
    const auto lastColumn = static_cast<int>(std::floor((viewer.x + options.loadRadius - origin.x) / size));
    const auto firstRow = static_cast<int>(std::floor((viewer.z - options.loadRadius - origin.z) / size));
    const auto lastRow = static_cast<int>(std::floor((viewer.z + options.loadRadius - origin.z) / size));
    for (int row = firstRow; row <= lastRow; ++row) {
        for (int column = firstColumn; column <= lastColumn; ++column) {
            const Key key{.column = column, .row = row};
            if (getDistance(key, viewer) > options.loadRadius || find(key) != nullptr || isWanted(key)) {
                continue;
            }

            waiting.push_back({.key = key, .place = getPlace(key)});
            changes.wanted.push_back(key);
        }
    }

    // clang-format off
    std::ranges::sort(changes.wanted, [this, viewer](const Key& lhs, const Key& rhs) {
        return getDistance(lhs, viewer) < getDistance(rhs, viewer);
    });
    // clang-format on
    refreshTiles();
    return changes;
}

bool TerrainTiles3D::isWanted(Key key) const noexcept {
    return std::ranges::find(waiting, key, &Waiting::key) != waiting.end();
}

// Copies onto the edges of the new tile the samples that its placed neighbors share with it, and onto its corners those of the tiles that touch it there alone.
void TerrainTiles3D::shareEdges(Key key, Terrain3D& terrain) const {
    const int last = options.tile.resolution - 1;
    std::vector<float> heights(terrain.getHeights().begin(), terrain.getHeights().end());
    const auto side = static_cast<std::size_t>(last + 1);
    bool shared = false;
    const std::array<const Terrain3D*, 4> neighbors = {find({key.column - 1, key.row}), find({key.column + 1, key.row}), find({key.column, key.row - 1}), find({key.column, key.row + 1})};
    for (int sample = 0; sample <= last; ++sample) {
        const auto along = static_cast<std::size_t>(sample);
        const auto end = static_cast<std::size_t>(last);
        if (neighbors[0] != nullptr) {
            heights[along * side] = neighbors[0]->getHeights()[along * side + end];
        }
        if (neighbors[1] != nullptr) {
            heights[along * side + end] = neighbors[1]->getHeights()[along * side];
        }
        if (neighbors[2] != nullptr) {
            heights[along] = neighbors[2]->getHeights()[end * side + along];
        }
        if (neighbors[3] != nullptr) {
            heights[end * side + along] = neighbors[3]->getHeights()[along];
        }
        shared = shared || neighbors[0] != nullptr || neighbors[1] != nullptr || neighbors[2] != nullptr || neighbors[3] != nullptr;
    }

    for (const int columnStep : {-1, 1}) {
        for (const int rowStep : {-1, 1}) {
            if (const Terrain3D* corner = find({key.column + columnStep, key.row + rowStep})) {
                const auto column = static_cast<std::size_t>(columnStep > 0 ? last : 0);
                const auto row = static_cast<std::size_t>(rowStep > 0 ? last : 0);
                heights[row * side + column] = corner->getHeights()[(static_cast<std::size_t>(last) - row) * side + static_cast<std::size_t>(last) - column];
                shared = true;
            }
        }
    }

    if (shared) {
        terrain.setHeights(heights);
    }
}

Terrain3D& TerrainTiles3D::place(Key key, std::shared_ptr<Terrain3D> terrain) {
    if (!terrain) {
        throw std::invalid_argument("A tile of terrain tiles takes a terrain.");
    }

    const auto wanted = std::ranges::find(waiting, key, &Waiting::key);
    if (wanted == waiting.end()) {
        throw std::invalid_argument(std::format("The terrain tiles do not wait for the tile at column {} and row {}, which is placed or was let go while it loaded.", key.column, key.row));
    }

    const Terrain3D::Options& expected = options.tile;
    const Terrain3D::Options& given = terrain->getOptions();
    const bool same = given.resolution == expected.resolution && given.size == expected.size && given.height == expected.height && given.chunkCells == expected.chunkCells && given.layers == expected.layers && given.densityMaps == expected.densityMaps;
    if (!same || given.position != wanted->place) {
        throw std::invalid_argument("The terrain of a tile takes the options that the tiles give it.");
    }

    // The grid may have moved while the tile loaded, so the tile stands where its place is now.
    terrain->setPosition(getPlace(key));
    shareEdges(key, *terrain);
    waiting.erase(wanted);
    slots.push_back(Slot{.key = key, .terrain = std::move(terrain)});
    refreshTiles();
    return *slots.back().terrain;
}

std::optional<std::size_t> TerrainTiles3D::findSlot(Key key) const noexcept {
    for (std::size_t index = 0; index < slots.size(); ++index) {
        if (slots[index].key == key) {
            return index;
        }
    }

    return std::nullopt;
}

Terrain3D* TerrainTiles3D::find(Key key) noexcept {
    const std::optional<std::size_t> slot = findSlot(key);
    return slot ? slots[*slot].terrain.get() : nullptr;
}

const Terrain3D* TerrainTiles3D::find(Key key) const noexcept {
    const std::optional<std::size_t> slot = findSlot(key);
    return slot ? slots[*slot].terrain.get() : nullptr;
}

std::shared_ptr<Terrain3D> TerrainTiles3D::share(Key key) const noexcept {
    const std::optional<std::size_t> slot = findSlot(key);
    return slot ? slots[*slot].terrain : nullptr;
}

void TerrainTiles3D::refreshTiles() {
    tiles.clear();
    for (const Slot& slot : slots) {
        tiles.push_back(TerrainLod3D::Tile{.terrain = slot.terrain.get(), .column = slot.key.column, .row = slot.key.row});
    }
}

const Terrain3D* TerrainTiles3D::findAt(float x, float z) const noexcept {
    const math::Vec3 origin = options.tile.position;
    const float column = std::floor((x - origin.x) / options.tile.size);
    const float row = std::floor((z - origin.z) / options.tile.size);
    const auto reach = static_cast<float>(kMaxPlace);
    if (!(std::fabs(column) <= reach && std::fabs(row) <= reach)) {
        return nullptr;
    }

    return find({.column = static_cast<int>(column), .row = static_cast<int>(row)});
}

std::optional<float> TerrainTiles3D::getHeight(float x, float z) const noexcept {
    const Terrain3D* terrain = findAt(x, z);
    return terrain != nullptr ? terrain->getHeight(x, z) : std::nullopt;
}

std::optional<math::Vec3> TerrainTiles3D::getNormal(float x, float z) const noexcept {
    const Terrain3D* terrain = findAt(x, z);
    return terrain != nullptr ? terrain->getNormal(x, z) : std::nullopt;
}

std::optional<math::RayHit3D> TerrainTiles3D::raycast(const math::Ray3D& ray) const noexcept {
    std::optional<math::RayHit3D> nearest;
    for (const Slot& slot : slots) {
        const std::optional<math::RayHit3D> hit = slot.terrain->raycast(ray);
        if (hit && (!nearest || hit->distance < nearest->distance)) {
            nearest = hit;
        }
    }

    return nearest;
}

} // namespace haylen::terrain3d
