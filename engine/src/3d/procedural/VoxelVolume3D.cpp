#include "haylen/3d/procedural/VoxelVolume3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/spatial/GridRay.hpp"

namespace haylen::procedural3d {

VoxelVolume3D::VoxelVolume3D(const Options& value) : options(value) {
    if (!(options.voxelSize > 0.0F) || !std::isfinite(options.voxelSize) || !options.origin.isFinite()) {
        throw std::invalid_argument("The voxel size of a voxel volume must be above 0 and finite, and its origin finite.");
    }

    if (options.chunkSize < kMinChunkSize || options.chunkSize > kMaxChunkSize) {
        throw std::invalid_argument(std::format("The chunks of a voxel volume have from {} to {} voxels along each side.", kMinChunkSize, kMaxChunkSize));
    }
}

std::uint64_t VoxelVolume3D::getKey(const spatial3d::Cell& chunk) noexcept {
    const auto bias = [](int value) { return static_cast<std::uint64_t>(value + kKeyBias); };
    return (bias(chunk.y) << (2 * kKeyBits)) | (bias(chunk.z) << kKeyBits) | bias(chunk.x);
}

spatial3d::Cell VoxelVolume3D::getChunk(std::uint64_t key) noexcept {
    const auto take = [key](int shift) { return static_cast<int>((key >> shift) & ((std::uint64_t{1} << kKeyBits) - 1)) - kKeyBias; };
    return {take(0), take(2 * kKeyBits), take(kKeyBits)};
}

template <typename Keys> std::vector<spatial3d::Cell> VoxelVolume3D::sortChunks(const Keys& keys) {
    std::vector<std::uint64_t> sorted(keys.begin(), keys.end());
    std::ranges::sort(sorted);
    std::vector<spatial3d::Cell> cells;
    cells.reserve(sorted.size());
    for (const std::uint64_t key : sorted) {
        cells.push_back(getChunk(key));
    }

    return cells;
}

void VoxelVolume3D::check(const spatial3d::Cell& low, const spatial3d::Cell& high) {
    const std::array<std::pair<int, int>, 3> sides{{{low.x, high.x}, {low.y, high.y}, {low.z, high.z}}};
    std::size_t count = 1;
    for (const auto& [first, last] : sides) {
        if (first < -kMaxCell || last > kMaxCell || first > last) {
            throw std::invalid_argument(std::format("The voxels of a volume count from {} to {} along each axis, and a box of them runs from its lowest voxel to its highest one.", -kMaxCell, kMaxCell));
        }
        count = std::min(count, kMaxFill + 1) * static_cast<std::size_t>(last - first + 1);
    }

    if (count > kMaxFill) {
        throw std::invalid_argument(std::format("One call fills up to {} voxels. Fill a larger box in parts.", kMaxFill));
    }
}

spatial3d::Cell VoxelVolume3D::getChunkOf(const spatial3d::Cell& cell) const noexcept {
    // clang-format off
    const auto divide = [this](int value) {
        return value / options.chunkSize - (value % options.chunkSize < 0 ? 1 : 0);
    };
    // clang-format on
    return {divide(cell.x), divide(cell.y), divide(cell.z)};
}

VoxelVolume3D::Block VoxelVolume3D::getBlock(const spatial3d::Cell& cell) const noexcept {
    const spatial3d::Cell chunk = getChunkOf(cell);
    const std::span<const Block> blocks = getChunkBlocks(chunk);
    if (blocks.empty()) {
        return kAir;
    }

    return blocks[getIndex(cell.x - chunk.x * options.chunkSize, cell.y - chunk.y * options.chunkSize, cell.z - chunk.z * options.chunkSize)];
}

std::span<const VoxelVolume3D::Block> VoxelVolume3D::getChunkBlocks(const spatial3d::Cell& chunk) const noexcept {
    const bool isInside = std::max({chunk.x, chunk.y, chunk.z}) < kKeyBias && std::min({chunk.x, chunk.y, chunk.z}) > -kKeyBias;
    const auto found = isInside ? chunks.find(getKey(chunk)) : chunks.end();
    if (found == chunks.end()) {
        return {};
    }

    return found->second.blocks;
}

template <typename Write> void VoxelVolume3D::change(const spatial3d::Cell& low, const spatial3d::Cell& high, const Write& write) {
    const spatial3d::Cell first = getChunkOf(low);
    const spatial3d::Cell last = getChunkOf(high);
    const int side = options.chunkSize;
    for (int layer = first.z; layer <= last.z; ++layer) {
        for (int row = first.y; row <= last.y; ++row) {
            for (int column = first.x; column <= last.x; ++column) {
                const spatial3d::Cell corner{column * side, row * side, layer * side};
                const Part part{
                    {std::max(low.x - corner.x, 0), std::max(low.y - corner.y, 0), std::max(low.z - corner.z, 0)},
                    {std::min(high.x - corner.x, side - 1), std::min(high.y - corner.y, side - 1), std::min(high.z - corner.z, side - 1)},
                };
                changeChunk({column, row, layer}, part, write);
            }
        }
    }
}

template <typename Write> void VoxelVolume3D::changeChunk(const spatial3d::Cell& chunk, const Part& part, const Write& write) {
    const spatial3d::Cell corner{chunk.x * options.chunkSize, chunk.y * options.chunkSize, chunk.z * options.chunkSize};
    const std::uint64_t key = getKey(chunk);
    auto found = chunks.find(key);
    constexpr int kNone = std::numeric_limits<int>::max();
    Part changed{{kNone, kNone, kNone}, {-1, -1, -1}};
    for (int z = part.low.z; z <= part.high.z; ++z) {
        for (int y = part.low.y; y <= part.high.y; ++y) {
            for (int x = part.low.x; x <= part.high.x; ++x) {
                const std::size_t index = getIndex(x, y, z);
                const Block before = found == chunks.end() ? kAir : found->second.blocks[index];
                const Block after = write(spatial3d::Cell{corner.x + x, corner.y + y, corner.z + z}, before);
                if (after == before) {
                    continue;
                }

                if (found == chunks.end()) {
                    const auto side = static_cast<std::size_t>(options.chunkSize);
                    found = chunks.emplace(key, Chunk{std::vector<Block>(side * side * side, kAir), 0}).first;
                }
                Chunk& stored = found->second;
                stored.blocks[index] = after;
                stored.count = stored.count + (after != kAir ? 1 : 0) - (before != kAir ? 1 : 0);
                changed.low = {std::min(changed.low.x, x), std::min(changed.low.y, y), std::min(changed.low.z, z)};
                changed.high = {std::max(changed.high.x, x), std::max(changed.high.y, y), std::max(changed.high.z, z)};
            }
        }
    }

    if (changed.high.x < 0) {
        return;
    }

    markChanged(chunk, changed);
    if (found->second.count == 0) {
        chunks.erase(found);
    }
}

void VoxelVolume3D::markChanged(const spatial3d::Cell& chunk, const Part& part) {
    const int last = options.chunkSize - 1;
    for (int z = part.low.z == 0 ? -1 : 0; z <= (part.high.z == last ? 1 : 0); ++z) {
        for (int y = part.low.y == 0 ? -1 : 0; y <= (part.high.y == last ? 1 : 0); ++y) {
            for (int x = part.low.x == 0 ? -1 : 0; x <= (part.high.x == last ? 1 : 0); ++x) {
                const std::uint64_t key = getKey({chunk.x + x, chunk.y + y, chunk.z + z});
                if (chunks.contains(key)) {
                    changes.insert(key);
                }
            }
        }
    }
}

void VoxelVolume3D::setBlock(const spatial3d::Cell& cell, Block block) {
    fill(cell, cell, block);
}

void VoxelVolume3D::fill(const spatial3d::Cell& low, const spatial3d::Cell& high, Block block) {
    check(low, high);
    change(low, high, [block](const spatial3d::Cell&, Block) { return block; });
}

void VoxelVolume3D::fillGround(const Ground& ground) {
    if (ground.width < 1 || ground.depth < 1 || ground.heights.size() != static_cast<std::size_t>(ground.width) * static_cast<std::size_t>(ground.depth)) {
        throw std::invalid_argument("The ground of a voxel volume needs a width and a depth of at least one column and one height for each column.");
    }

    if (ground.layers.empty() || !std::ranges::all_of(ground.layers, [](const Layer& layer) { return layer.thickness >= 1; })) {
        throw std::invalid_argument("The ground of a voxel volume needs at least one layer, each at least one voxel thick.");
    }

    const spatial3d::Cell low{ground.x, ground.bottom, ground.z};
    check(low, low);

    // The tops count the voxels whose centers lie under the height of their column.
    std::vector<int> tops;
    tops.reserve(ground.heights.size());
    int highest = ground.bottom - 1;
    for (const float height : ground.heights) {
        const float top = std::floor(height / options.voxelSize + 0.5F) - 1.0F;
        if (!(std::fabs(top) <= static_cast<float>(kMaxCell))) {
            throw std::invalid_argument("The heights of the ground of a voxel volume must be finite and inside the volume.");
        }
        tops.push_back(static_cast<int>(top));
        highest = std::max(highest, tops.back());
    }

    if (highest < ground.bottom) {
        return;
    }

    const spatial3d::Cell high{ground.x + ground.width - 1, highest, ground.z + ground.depth - 1};
    check(low, high);

    // clang-format off
    change(low, high, [&ground, &tops](const spatial3d::Cell& cell, Block before) {
        const std::size_t column = static_cast<std::size_t>(cell.z - ground.z) * static_cast<std::size_t>(ground.width) + static_cast<std::size_t>(cell.x - ground.x);
        int depth = tops[column] - cell.y;
        if (depth < 0) {
            return before;
        }

        for (const Layer& layer : ground.layers.first(ground.layers.size() - 1)) {
            if (depth < layer.thickness) {
                return layer.block;
            }
            depth -= layer.thickness;
        }

        return ground.layers.back().block;
    });
    // clang-format on
}

void VoxelVolume3D::fillVeins(const Veins& veins) {
    if (!(veins.frequency > 0.0F) || !std::isfinite(veins.frequency) || !std::isfinite(veins.level)) {
        throw std::invalid_argument("The frequency of the veins of a voxel volume must be above 0 and finite, and their level finite.");
    }

    if (veins.fractal.octaves < 1 || veins.fractal.octaves > math::Noise3D::kMaxOctaves) {
        throw std::invalid_argument(std::format("The veins of a voxel volume sum from 1 to {} octaves.", math::Noise3D::kMaxOctaves));
    }

    check(veins.low, veins.high);
    const math::Vec3 low = getCenter(veins.low);
    const math::Vec3 high = getCenter(veins.high);
    if (!veins.fractal.isBoundedWithin(math::Vec3::max(low * -1.0F, math::Vec3::max(high, {})).getLength() * veins.frequency)) {
        throw std::invalid_argument("The lacunarity, the gain and the ping-pong strength of the veins of a voxel volume must be finite, the gain at least 0, and so small that every octave of the noise stays finite.");
    }

    const math::Noise3D noise(veins.seed);

    // clang-format off
    change(veins.low, veins.high, [this, &veins, &noise](const spatial3d::Cell& cell, Block before) {
        const bool isKept = veins.replaces ? before != *veins.replaces : before == veins.block;
        if (isKept || noise.fractal(getCenter(cell) * veins.frequency, veins.fractal) <= veins.level) {
            return before;
        }

        return veins.block;
    });
    // clang-format on
}

std::vector<spatial3d::Cell> VoxelVolume3D::getChunks() const {
    std::vector<std::uint64_t> keys;
    keys.reserve(chunks.size());
    for (const auto& [key, chunk] : chunks) {
        keys.push_back(key);
    }

    return sortChunks(keys);
}

std::vector<spatial3d::Cell> VoxelVolume3D::takeChanges() {
    return sortChunks(std::exchange(changes, {}));
}

void VoxelVolume3D::setChunkBlocks(const spatial3d::Cell& chunk, std::span<const Block> blocks) {
    const auto side = static_cast<std::size_t>(options.chunkSize);
    if (blocks.size() != side * side * side) {
        throw std::invalid_argument(std::format("A chunk of this voxel volume holds {} blocks, but the list holds {}.", side * side * side, blocks.size()));
    }

    const int farthest = kMaxCell / options.chunkSize;
    if (std::max({chunk.x, chunk.y, chunk.z}) >= farthest || std::min({chunk.x, chunk.y, chunk.z}) <= -farthest) {
        throw std::invalid_argument(std::format("The chunks of this voxel volume count from {} to {} along each axis.", 1 - farthest, farthest - 1));
    }

    const spatial3d::Cell corner{chunk.x * options.chunkSize, chunk.y * options.chunkSize, chunk.z * options.chunkSize};
    const int last = options.chunkSize - 1;

    // clang-format off
    changeChunk(chunk, {{}, {last, last, last}}, [this, &blocks, &corner](const spatial3d::Cell& cell, Block) {
        return blocks[getIndex(cell.x - corner.x, cell.y - corner.y, cell.z - corner.z)];
    });
    // clang-format on
}

VoxelVolume3D::Section VoxelVolume3D::copySection(const spatial3d::Cell& chunk) const {
    const int side = options.chunkSize;
    Section section;
    section.size = side;
    section.options = options;
    section.first = {chunk.x * side, chunk.y * side, chunk.z * side};
    section.blocks.assign(static_cast<std::size_t>(side + 2) * static_cast<std::size_t>(side + 2) * static_cast<std::size_t>(side + 2), kAir);
    for (int layer = -1; layer <= 1; ++layer) {
        for (int row = -1; row <= 1; ++row) {
            for (int column = -1; column <= 1; ++column) {
                const std::span<const Block> blocks = getChunkBlocks({chunk.x + column, chunk.y + row, chunk.z + layer});
                if (blocks.empty()) {
                    continue;
                }

                // The neighbors give the one layer of voxels that touches the chunk.
                for (int z = std::max(layer * side, -1); z <= std::min(layer * side + side - 1, side); ++z) {
                    for (int y = std::max(row * side, -1); y <= std::min(row * side + side - 1, side); ++y) {
                        for (int x = std::max(column * side, -1); x <= std::min(column * side + side - 1, side); ++x) {
                            section.blocks[section.getIndex(x, y, z)] = blocks[getIndex(x - column * side, y - row * side, z - layer * side)];
                        }
                    }
                }
            }
        }
    }

    return section;
}

math::Box3D VoxelVolume3D::getChunkBounds(const spatial3d::Cell& chunk) const noexcept {
    const int side = options.chunkSize;
    return {getCorner(options, {chunk.x * side, chunk.y * side, chunk.z * side}), getCorner(options, {(chunk.x + 1) * side, (chunk.y + 1) * side, (chunk.z + 1) * side})};
}

spatial3d::Cell VoxelVolume3D::getCellAt(math::Vec3 point) const noexcept {
    // clang-format off
    const auto find = [this](float place, float start) {
        constexpr auto kFarthest = static_cast<float>(kMaxCell);
        return static_cast<int>(std::clamp(std::floor((place - start) / options.voxelSize), -kFarthest, kFarthest));
    };
    // clang-format on
    return {find(point.x, options.origin.x), find(point.y, options.origin.y), find(point.z, options.origin.z)};
}

math::Vec3 VoxelVolume3D::getCenter(const spatial3d::Cell& cell) const noexcept {
    return options.origin + math::Vec3{static_cast<float>(cell.x) + 0.5F, static_cast<float>(cell.y) + 0.5F, static_cast<float>(cell.z) + 0.5F} * options.voxelSize;
}

std::optional<VoxelVolume3D::Hit> VoxelVolume3D::raycast(const math::Ray3D& ray, std::span<const Block> skipped) const {
    if (chunks.empty() || !ray.origin.isFinite() || !ray.direction.isFinite() || std::isnan(ray.length)) {
        return std::nullopt;
    }

    // The walk ends past the farthest chunk, so a ray without end stops too.
    float farthest = 0.0F;
    for (const auto& [key, chunk] : chunks) {
        const math::Box3D box = getChunkBounds(getChunk(key));
        farthest = std::max(farthest, (box.getCenter() - ray.origin).getLength() + box.getHalfExtents().getLength());
    }

    const math::Ray3D walk{ray.origin - options.origin, ray.direction, std::min(ray.length, farthest)};
    std::optional<Hit> hit;

    // clang-format off
    spatial3d::GridRay::traverse(walk, {options.voxelSize, options.voxelSize, options.voxelSize}, [&](const spatial3d::Cell& cell, float distance, math::Vec3 normal) {
        const Block block = getBlock(cell);
        if (block == kAir || std::ranges::find(skipped, block) != skipped.end()) {
            return true;
        }

        hit = Hit{cell, block, ray.at(distance), normal, distance, ray.fractionAt(distance)};
        return false;
    });
    // clang-format on
    return hit;
}

} // namespace haylen::procedural3d
