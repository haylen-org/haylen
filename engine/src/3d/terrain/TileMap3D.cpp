#include "haylen/3d/terrain/TileMap3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::terrain3d {

void TileMap3D::describe(core::TypeBuilder<TileMap3D>& type) {
    type.name("TileMap3D");
    type.property<&TileMap3D::getCellSize>("cellSize").property<&TileMap3D::size>("tileCount").property<&TileMap3D::getRevision>("revision");
}

TileMap3D::TileMap3D(std::shared_ptr<Tileset3D> tileset, math::Vec3 size) : tiles(std::move(tileset)), cellSize(size) {
    if (!tiles) {
        throw std::invalid_argument("A tile map needs a tileset.");
    }

    checkCellSize(size);
}

void TileMap3D::checkCellSize(math::Vec3 value) {
    if (!value.isFinite() || !(value.x > 0.0F && value.y > 0.0F && value.z > 0.0F)) {
        throw std::invalid_argument("The cells of a tile map need finite sides above zero.");
    }
}

void TileMap3D::setTransform(const math::Mat4& value) {
    if (value == transform) {
        return;
    }

    graphics3d::RenderWorld3D::checkTransform(value);
    if (!value.isAffine()) {
        throw std::invalid_argument("The transform of a tile map must move, turn and scale it alone, without a projection.");
    }

    transform = value;
    inverse = value.isInvertible() ? std::optional(value.getAffineInverse()) : std::nullopt;
}

// The shift of a negative number rounds down, so the cells below zero fall into the chunks below zero.
TileMap3D::ChunkPlace TileMap3D::getChunkPlace(const spatial3d::Cell3D& cell) noexcept {
    constexpr int kShift = std::countr_zero(static_cast<unsigned>(kChunkCells));
    return {.z = cell.z >> kShift, .y = cell.y >> kShift, .x = cell.x >> kShift};
}

std::size_t TileMap3D::getIndex(const spatial3d::Cell3D& cell) noexcept {
    constexpr int kMask = kChunkCells - 1;
    return static_cast<std::size_t>(((cell.z & kMask) * kChunkCells + (cell.y & kMask)) * kChunkCells + (cell.x & kMask));
}

std::uint32_t TileMap3D::pack(const Tile& tile) noexcept {
    if (tile.tile == Tile::kEmpty) {
        return 0;
    }

    return static_cast<std::uint32_t>(tile.tile + 1) * TileOrientation3D::kCount + static_cast<std::uint32_t>(tile.orientation.wrapped().getIndex());
}

TileMap3D::Tile TileMap3D::unpack(std::uint32_t value) noexcept {
    if (value == 0) {
        return {};
    }

    const int orientation = static_cast<int>(value % TileOrientation3D::kCount);
    return {.tile = static_cast<std::int32_t>(value / TileOrientation3D::kCount) - 1, .orientation = {static_cast<TileOrientation3D::Direction>(orientation / TileOrientation3D::kTurns), orientation % TileOrientation3D::kTurns}};
}

void TileMap3D::checkCell(const spatial3d::Cell3D& cell) {
    for (const int number : {cell.x, cell.y, cell.z}) {
        if (number < -kMaxCoordinate || number > kMaxCoordinate) {
            throw std::invalid_argument(std::format("The cell ({}, {}, {}) lies too far away. A tile map reaches {} cells from the first one along each axis.", cell.x, cell.y, cell.z, kMaxCoordinate));
        }
    }
}

void TileMap3D::checkTile(const Tile& tile) const {
    if (tile.tile != Tile::kEmpty) {
        static_cast<void>(tiles->getTile(tile.tile));
    }
}

void TileMap3D::checkRoom(const spatial3d::Cell3D& lowest, const spatial3d::Cell3D& highest) const {
    const ChunkPlace first = getChunkPlace(lowest);
    const ChunkPlace last = getChunkPlace(highest);
    const auto held = static_cast<std::uint64_t>(std::ranges::count_if(chunks, [&](const auto& chunk) { return contains(first, last, chunk.first); }));
    const std::uint64_t wanted = static_cast<std::uint64_t>(last.x - first.x + 1) * static_cast<std::uint64_t>(last.y - first.y + 1) * static_cast<std::uint64_t>(last.z - first.z + 1);
    if (wanted - held > kMaxChunks - chunks.size()) {
        throw std::invalid_argument(std::format("The box from the cell ({}, {}, {}) to the cell ({}, {}, {}) does not fit into the tile map, which holds at most {} chunks of {} cells on a side.", lowest.x, lowest.y, lowest.z, highest.x, highest.y, highest.z, kMaxChunks, kChunkCells));
    }
}

bool TileMap3D::contains(const ChunkPlace& first, const ChunkPlace& last, const ChunkPlace& place) noexcept {
    return place.x >= first.x && place.x <= last.x && place.y >= first.y && place.y <= last.y && place.z >= first.z && place.z <= last.z;
}

TileMap3D::Tile TileMap3D::getTile(const spatial3d::Cell3D& cell) const noexcept {
    const auto found = chunks.find(getChunkPlace(cell));
    return found == chunks.end() ? Tile{} : unpack(found->second.cells[getIndex(cell)]);
}

void TileMap3D::write(const spatial3d::Cell3D& cell, std::uint32_t value) {
    const ChunkPlace place = getChunkPlace(cell);
    auto found = chunks.find(place);
    if (found == chunks.end()) {
        if (value == 0) {
            return;
        }
        if (chunks.size() == kMaxChunks) {
            throw std::invalid_argument(std::format("A tile map holds at most {} chunks of {} cells on a side. Split a world this large into several maps.", kMaxChunks, kChunkCells));
        }

        found = chunks.emplace(place, Chunk{}).first;
        found->second.cells.resize(kChunkSize);
    }

    Chunk& chunk = found->second;
    std::uint32_t& held = chunk.cells[getIndex(cell)];
    if (held == value) {
        return;
    }

    chunk.count = chunk.count + (value != 0 ? 1 : 0) - (held != 0 ? 1 : 0);
    held = value;
    chunk.revision = ++revision;
    if (chunk.count == 0) {
        chunks.erase(found);
    }
}

void TileMap3D::setTile(const spatial3d::Cell3D& cell, const Tile& tile) {
    checkCell(cell);
    checkTile(tile);
    write(cell, pack(tile));
}

void TileMap3D::fill(const spatial3d::Cell3D& corner, const spatial3d::Cell3D& opposite, const Tile& tile) {
    checkCell(corner);
    checkCell(opposite);
    checkTile(tile);
    const spatial3d::Cell3D lowest{std::min(corner.x, opposite.x), std::min(corner.y, opposite.y), std::min(corner.z, opposite.z)};
    const spatial3d::Cell3D highest{std::max(corner.x, opposite.x), std::max(corner.y, opposite.y), std::max(corner.z, opposite.z)};
    const ChunkPlace first = getChunkPlace(lowest);
    const ChunkPlace last = getChunkPlace(highest);

    // A box that empties cells visits only the chunks that hold tiles, so it costs nothing where the map is empty.
    std::vector<ChunkPlace> places;
    if (tile.tile == Tile::kEmpty) {
        for (const auto& [place, chunk] : chunks) {
            if (contains(first, last, place)) {
                places.push_back(place);
            }
        }
    } else {
        checkRoom(lowest, highest);
        for (int z = first.z; z <= last.z; ++z) {
            for (int y = first.y; y <= last.y; ++y) {
                for (int x = first.x; x <= last.x; ++x) {
                    places.push_back({.z = z, .y = y, .x = x});
                }
            }
        }
    }

    const std::uint32_t value = pack(tile);
    for (const ChunkPlace& place : places) {
        const spatial3d::Cell3D base{place.x * kChunkCells, place.y * kChunkCells, place.z * kChunkCells};
        for (int z = std::max(lowest.z, base.z); z <= std::min(highest.z, base.z + kChunkCells - 1); ++z) {
            for (int y = std::max(lowest.y, base.y); y <= std::min(highest.y, base.y + kChunkCells - 1); ++y) {
                for (int x = std::max(lowest.x, base.x); x <= std::min(highest.x, base.x + kChunkCells - 1); ++x) {
                    write({x, y, z}, value);
                }
            }
        }
    }
}

spatial3d::Cell3D TileMap3D::checkRegion(const Region& region) {
    checkCell(region.corner);
    std::size_t count = 1;
    for (const int side : {region.width, region.height, region.depth}) {
        if (side < 1 || static_cast<std::size_t>(side) > kMaxRegionCells / count) {
            throw std::invalid_argument(std::format("A region of a tile map holds from 1 to {} cells, and one of {} by {} by {} does not.", kMaxRegionCells, region.width, region.height, region.depth));
        }

        count *= static_cast<std::size_t>(side);
    }

    const spatial3d::Cell3D highest{region.corner.x + region.width - 1, region.corner.y + region.height - 1, region.corner.z + region.depth - 1};
    checkCell(highest);
    return highest;
}

std::vector<TileMap3D::Tile> TileMap3D::readCells(const Region& region) const {
    std::vector<Tile> cells;
    readCells(region, cells);
    return cells;
}

// Each row crosses the chunks along `x`, which are looked up once for their cells of the row.
void TileMap3D::readCells(const Region& region, std::vector<Tile>& cells) const {
    const spatial3d::Cell3D highest = checkRegion(region);
    cells.clear();
    for (int z = region.corner.z; z <= highest.z; ++z) {
        for (int y = region.corner.y; y <= highest.y; ++y) {
            for (int x = region.corner.x; x <= highest.x;) {
                const ChunkPlace place = getChunkPlace({x, y, z});
                const int end = std::min(highest.x + 1, (place.x + 1) * kChunkCells);
                const auto found = chunks.find(place);
                for (; x < end; ++x) {
                    cells.push_back(found == chunks.end() ? Tile{} : unpack(found->second.cells[getIndex({x, y, z})]));
                }
            }
        }
    }
}

void TileMap3D::writeCells(const Region& region, std::span<const Tile> cells) {
    const spatial3d::Cell3D highest = checkRegion(region);
    const std::size_t count = static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height) * static_cast<std::size_t>(region.depth);
    if (cells.size() != count) {
        throw std::invalid_argument(std::format("A region of {} cells of a tile map takes as many tiles, but it was given {}.", count, cells.size()));
    }

    checkRoom(region.corner, highest);
    for (const Tile& tile : cells) {
        checkTile(tile);
    }

    std::size_t index = 0;
    for (int z = region.corner.z; z <= highest.z; ++z) {
        for (int y = region.corner.y; y <= highest.y; ++y) {
            for (int x = region.corner.x; x <= highest.x; ++x) {
                write({x, y, z}, pack(cells[index++]));
            }
        }
    }
}

void TileMap3D::setTiles(const procedural3d::TileGrid3D& grid, const spatial3d::Cell3D& corner) {
    std::vector<Tile> cells;
    cells.reserve(grid.getTiles().size());
    for (const procedural3d::TileGrid3D::Tile& item : grid.getTiles()) {
        cells.push_back({.tile = item.tile, .orientation = {.turns = item.turns}});
    }

    writeCells({.corner = corner, .width = grid.getWidth(), .height = grid.getHeight(), .depth = grid.getDepth()}, cells);
}

void TileMap3D::clear() {
    chunks.clear();
    ++revision;
}

void TileMap3D::assign(const TileMap3D& other) {
    tiles = other.tiles;
    cellSize = other.cellSize;
    chunks = other.chunks;
    ++revision;
    for (auto& [place, chunk] : chunks) {
        chunk.revision = ++revision;
    }
}

std::size_t TileMap3D::size() const noexcept {
    std::size_t count = 0;
    for (const auto& [place, chunk] : chunks) {
        count += chunk.count;
    }

    return count;
}

std::vector<TileMap3D::Entry> TileMap3D::getEntries(const ChunkPlace& place) const {
    std::vector<Entry> entries;
    const auto found = chunks.find(place);
    if (found == chunks.end()) {
        return entries;
    }

    entries.reserve(found->second.count);
    std::size_t index = 0;
    for (int z = 0; z < kChunkCells; ++z) {
        for (int y = 0; y < kChunkCells; ++y) {
            for (int x = 0; x < kChunkCells; ++x) {
                if (const std::uint32_t value = found->second.cells[index++]; value != 0) {
                    entries.push_back({.cell = {place.x * kChunkCells + x, place.y * kChunkCells + y, place.z * kChunkCells + z}, .tile = unpack(value)});
                }
            }
        }
    }

    return entries;
}

std::optional<std::pair<spatial3d::Cell3D, spatial3d::Cell3D>> TileMap3D::getExtent() const {
    std::optional<std::pair<spatial3d::Cell3D, spatial3d::Cell3D>> extent;
    for (const auto& [place, chunk] : chunks) {
        for (const Entry& entry : getEntries(place)) {
            const spatial3d::Cell3D& cell = entry.cell;
            if (!extent) {
                extent = {cell, cell};
            }

            extent->first = {std::min(extent->first.x, cell.x), std::min(extent->first.y, cell.y), std::min(extent->first.z, cell.z)};
            extent->second = {std::max(extent->second.x, cell.x), std::max(extent->second.y, cell.y), std::max(extent->second.z, cell.z)};
        }
    }

    return extent;
}

math::Vec3 TileMap3D::getCorner(const ChunkPlace& place) const noexcept {
    return {static_cast<float>(place.x * kChunkCells) * cellSize.x, static_cast<float>(place.y * kChunkCells) * cellSize.y, static_cast<float>(place.z * kChunkCells) * cellSize.z};
}

// The tile turns around the center of its cell, half a cell above the origin of its space, which leaves the place of an upright tile as it is to the bit.
math::Mat4 TileMap3D::getPlacement(const spatial3d::Cell3D& cell, const TileOrientation3D& orientation) const noexcept {
    const math::Mat3 turned = orientation.toMatrix();
    const math::Vec3 middle{0.0F, cellSize.y * 0.5F, 0.0F};
    const math::Vec3 ground{(static_cast<float>(cell.x) + 0.5F) * cellSize.x, static_cast<float>(cell.y) * cellSize.y, (static_cast<float>(cell.z) + 0.5F) * cellSize.z};
    return math::Mat4::fromLinear(turned, ground + (middle - turned * middle));
}

spatial3d::Cell3D TileMap3D::getCell(math::Vec3 point) const {
    if (!inverse) {
        throw std::invalid_argument("The transform of the tile map flattens it, so no cell lies around a point.");
    }

    const math::Vec3 place = inverse->apply(point);
    const std::array<float, 3> cells{std::floor(place.x / cellSize.x), std::floor(place.y / cellSize.y), std::floor(place.z / cellSize.z)};
    if (!std::ranges::all_of(cells, [](float number) { return std::abs(number) <= static_cast<float>(kMaxCoordinate); })) {
        throw std::invalid_argument(std::format("The point ({}, {}, {}) lies in no cell. A tile map reaches {} cells from the first one along each axis.", point.x, point.y, point.z, kMaxCoordinate));
    }

    return {static_cast<int>(cells[0]), static_cast<int>(cells[1]), static_cast<int>(cells[2])};
}

math::Vec3 TileMap3D::getCenter(const spatial3d::Cell3D& cell) const noexcept {
    return transform.apply({(static_cast<float>(cell.x) + 0.5F) * cellSize.x, (static_cast<float>(cell.y) + 0.5F) * cellSize.y, (static_cast<float>(cell.z) + 0.5F) * cellSize.z});
}

std::optional<TileMap3D::Crossing> TileMap3D::cross(const ChunkPlace& place, const std::array<float, 3>& origin, const std::array<float, 3>& direction, float length) noexcept {
    const std::array<int, 3> places{place.x, place.y, place.z};
    Crossing crossing{.place = place, .end = length};
    for (int axis = 0; axis < 3; ++axis) {
        const auto index = static_cast<std::size_t>(axis);
        const auto lowest = static_cast<float>(places[index] * kChunkCells);
        const float highest = lowest + static_cast<float>(kChunkCells);
        if (direction[index] == 0.0F) {
            if (origin[index] < lowest || origin[index] >= highest) {
                return std::nullopt;
            }

            continue;
        }

        // A chunk that ends where the ray starts lies behind it.
        const float toLowest = (lowest - origin[index]) / direction[index];
        const float toHighest = (highest - origin[index]) / direction[index];
        const float leaves = std::max(toLowest, toHighest);
        if (leaves <= 0.0F) {
            return std::nullopt;
        }

        if (const float enters = std::min(toLowest, toHighest); enters > crossing.start) {
            crossing.start = enters;
            crossing.axis = axis;
        }
        crossing.end = std::min(crossing.end, leaves);
    }

    return crossing.start <= crossing.end ? std::optional(crossing) : std::nullopt;
}

std::optional<TileMap3D::Hit> TileMap3D::follow(const Crossing& crossing, const std::array<float, 3>& origin, const std::array<float, 3>& direction) const {
    const std::array<int, 3> places{crossing.place.x, crossing.place.y, crossing.place.z};
    std::array<int, 3> cell{};
    std::array<float, 3> next{};
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        // A ray that stands on the border of two cells goes on in the one that it heads for.
        const int lowest = places[axis] * kChunkCells;
        const float position = origin[axis] + direction[axis] * crossing.start;
        const float place = direction[axis] < 0.0F ? std::ceil(position) - 1.0F : std::floor(position);
        cell[axis] = static_cast<int>(std::clamp(place, static_cast<float>(lowest), static_cast<float>(lowest + kChunkCells - 1)));
        next[axis] = direction[axis] == 0.0F ? std::numeric_limits<float>::infinity() : (static_cast<float>(cell[axis] + (direction[axis] > 0.0F ? 1 : 0)) - origin[axis]) / direction[axis];
    }

    float distance = crossing.start;
    int entered = crossing.axis;
    while (distance <= crossing.end) {
        if (getTile({cell[0], cell[1], cell[2]}).tile != Tile::kEmpty) {
            break;
        }

        const auto axis = static_cast<std::size_t>(std::distance(next.begin(), std::ranges::min_element(next)));
        const int step = direction[axis] > 0.0F ? 1 : -1;
        distance = std::max(distance, next[axis]);
        entered = static_cast<int>(axis);
        cell[axis] += step;
        next[axis] = (static_cast<float>(cell[axis] + (step > 0 ? 1 : 0)) - origin[axis]) / direction[axis];
        if (cell[axis] < places[axis] * kChunkCells || cell[axis] >= (places[axis] + 1) * kChunkCells) {
            return std::nullopt;
        }
    }
    if (distance > crossing.end) {
        return std::nullopt;
    }

    // A ray that starts on a side of a full cell enters through it, and one that starts inside comes from the side against its strongest direction.
    if (entered == kInside) {
        std::pair<bool, float> strongest{false, 0.0F};
        for (std::size_t axis = 0; axis < cell.size(); ++axis) {
            const auto side = static_cast<float>(cell[axis] + (direction[axis] > 0.0F ? 0 : 1));
            const std::pair<bool, float> strength{direction[axis] != 0.0F && origin[axis] == side, std::abs(direction[axis])};
            if (strength > strongest) {
                strongest = strength;
                entered = static_cast<int>(axis);
            }
        }
    }

    const auto axis = static_cast<std::size_t>(entered);
    const bool forwards = direction[axis] > 0.0F;
    std::array<int, 3> neighbor = cell;
    neighbor[axis] += forwards ? -1 : 1;
    return Hit{.cell = {cell[0], cell[1], cell[2]}, .side = static_cast<TileOrientation3D::Direction>(entered + (forwards ? 3 : 0)), .neighbor = {neighbor[0], neighbor[1], neighbor[2]}, .distance = distance};
}

// The chunks do not overlap, so the first one along the ray with a full cell on its way holds the nearest hit.
std::optional<TileMap3D::Hit> TileMap3D::raycast(const math::Ray3D& ray) const {
    if (!ray.origin.isFinite() || !ray.direction.isFinite() || ray.direction.isZero() || !(ray.length >= 0.0F)) {
        throw std::invalid_argument("A ray needs a finite origin, a finite direction with a length above 0 and a length of 0 or more.");
    }
    if (!inverse) {
        return std::nullopt;
    }

    const math::Vec3 heading = ray.direction.getNormalized();
    const math::Vec3 start = inverse->apply(ray.origin);
    const math::Vec3 along = inverse->applyVector(heading);
    const std::array<float, 3> origin{start.x / cellSize.x, start.y / cellSize.y, start.z / cellSize.z};
    const std::array<float, 3> direction{along.x / cellSize.x, along.y / cellSize.y, along.z / cellSize.z};
    std::vector<Crossing> crossings;
    for (const auto& [place, chunk] : chunks) {
        if (const std::optional<Crossing> crossing = cross(place, origin, direction, ray.length)) {
            crossings.push_back(*crossing);
        }
    }

    std::ranges::stable_sort(crossings, {}, &Crossing::start);
    for (const Crossing& crossing : crossings) {
        if (std::optional<Hit> hit = follow(crossing, origin, direction)) {
            const spatial3d::Cell3D& from = hit->neighbor;
            const math::Vec3 side{static_cast<float>(from.x - hit->cell.x), static_cast<float>(from.y - hit->cell.y), static_cast<float>(from.z - hit->cell.z)};
            hit->point = ray.origin + heading * hit->distance;
            hit->normal = inverse->getTransposed().applyVector(side).getNormalized();
            hit->fraction = ray.fractionAt(hit->distance);
            return hit;
        }
    }

    return std::nullopt;
}

void TileMap3D::addTo(navigation3d::SourceGeometry3D& geometry) const {
    std::map<std::int32_t, Tileset3D::Surface> surfaces;
    for (const auto& [place, chunk] : chunks) {
        for (const Entry& entry : getEntries(place)) {
            auto found = surfaces.find(entry.tile.tile);
            if (found == surfaces.end()) {
                found = surfaces.emplace(entry.tile.tile, tiles->getNavigationSurface(entry.tile.tile)).first;
            }

            const Tileset3D::Surface& surface = found->second;
            if (!surface.indices.empty()) {
                geometry.addMesh(surface.positions, surface.indices, transform * getPlacement(entry.cell, entry.tile.orientation), tiles->getTile(entry.tile.tile).area);
            }
        }
    }
}

core::Json TileMap3D::save() const {
    core::Json names = core::Json::array();
    core::Json runs = core::Json::array();
    std::map<std::int32_t, std::size_t> numbers;
    for (const auto& [place, chunk] : chunks) {
        const std::vector<Entry> entries = getEntries(place);
        std::size_t first = 0;
        while (first < entries.size()) {
            const Entry& entry = entries[first];
            std::size_t count = 1;
            while (first + count < entries.size() && entries[first + count].tile == entry.tile && entries[first + count].cell == spatial3d::Cell3D{entry.cell.x + static_cast<int>(count), entry.cell.y, entry.cell.z}) {
                ++count;
            }

            const auto [number, added] = numbers.emplace(entry.tile.tile, numbers.size());
            if (added) {
                names.push_back(tiles->getTile(entry.tile.tile).name);
            }
            for (const std::int64_t value : {static_cast<std::int64_t>(entry.cell.x), static_cast<std::int64_t>(entry.cell.y), static_cast<std::int64_t>(entry.cell.z), static_cast<std::int64_t>(count), static_cast<std::int64_t>(number->second), static_cast<std::int64_t>(entry.tile.orientation.getIndex())}) {
                runs.push_back(value);
            }

            first += count;
        }
    }

    return core::Json{{"cellSize", core::Json::array({cellSize.x, cellSize.y, cellSize.z})}, {"tiles", std::move(names)}, {"runs", std::move(runs)}};
}

// A map holds many thousands of numbers, so only one that is no whole number goes through a reader of its own, which names its place.
std::array<std::int32_t, TileMap3D::kRunNumbers> TileMap3D::readRun(const core::JsonReader& runs, std::size_t first) {
    std::array<std::int32_t, kRunNumbers> numbers{};
    for (std::size_t index = 0; index < numbers.size(); ++index) {
        const core::Json& value = runs.getValue()[first + index];
        const std::int64_t number = value.is_number_integer() ? value.get<std::int64_t>() : runs.item(first + index).readInteger();
        if (!std::in_range<std::int32_t>(number)) {
            runs.item(first + index).fail("a whole number of 32 bits");
        }

        numbers[index] = static_cast<std::int32_t>(number);
    }

    return numbers;
}

void TileMap3D::restore(const core::JsonReader& reader) {
    reader.requireObject(kKeys);
    TileMap3D read(tiles, cellSize);
    reader.readInto("cellSize", read.cellSize);
    checkCellSize(read.cellSize);

    std::vector<std::int32_t> numbers;
    if (const std::optional<core::JsonReader> names = reader.find("tiles")) {
        numbers = names->readList<std::int32_t>([this](const core::JsonReader& name) { return tiles->requireTile(name.readText()); });
    }

    read.revision = revision + 1;
    if (const std::optional<core::JsonReader> runs = reader.find("runs")) {
        runs->requireList();
        if (runs->size() % kRunNumbers != 0) {
            runs->failBecause("holds runs of six numbers each: the first cell, the count of cells, the place of the tile among the names and the orientation.");
        }

        for (std::size_t first = 0; first < runs->size(); first += kRunNumbers) {
            const std::array<std::int32_t, kRunNumbers> run = readRun(*runs, first);
            const auto [x, y, z, count, name, orientation] = run;
            if (count < 1 || count > kMaxCoordinate) {
                runs->item(first + 3).fail(std::format("a count of cells from 1 to {}", kMaxCoordinate));
            }
            if (name < 0 || static_cast<std::size_t>(name) >= numbers.size()) {
                runs->item(first + 4).fail("the place of a tile among \"tiles\", which counts from 0");
            }
            if (orientation < 0 || orientation >= TileOrientation3D::kCount) {
                runs->item(first + 5).fail(std::format("the number of an orientation from 0 to {}", TileOrientation3D::kCount - 1));
            }

            checkCell({x, y, z});
            checkCell({x + count - 1, y, z});
            const std::uint32_t value = pack({.tile = numbers[static_cast<std::size_t>(name)], .orientation = TileOrientation3D::fromIndex(orientation)});
            for (int cell = x; cell < x + count; ++cell) {
                if (read.getTile({cell, y, z}).tile != Tile::kEmpty) {
                    runs->item(first).failBecause(std::format("starts a run with the cell ({}, {}, {}), which a run before it holds too.", cell, y, z));
                }

                read.write({cell, y, z}, value);
            }
        }
    }

    cellSize = read.cellSize;
    chunks = std::move(read.chunks);
    revision = read.revision;
}

} // namespace haylen::terrain3d
