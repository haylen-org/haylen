#include "haylen/3d/procedural/VoxelVolume3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/spatial/GridRay3D.hpp"

namespace haylen::procedural3d {

VoxelVolume3D::VoxelVolume3D(const Options& value) : options(value) {
    check(options);
}

void VoxelVolume3D::check(const Options& value) {
    if (!(value.voxelSize > 0.0F) || !std::isfinite(value.voxelSize) || !value.origin.isFinite()) {
        throw std::invalid_argument("The voxel size of a voxel volume must be above 0 and finite, and its origin finite.");
    }

    if (value.chunkSize < kMinChunkSize || value.chunkSize > kMaxChunkSize) {
        throw std::invalid_argument(std::format("The chunks of a voxel volume have from {} to {} voxels along each side.", kMinChunkSize, kMaxChunkSize));
    }
}

std::uint64_t VoxelVolume3D::getKey(const spatial3d::Cell3D& chunk) noexcept {
    const auto bias = [](int value) { return static_cast<std::uint64_t>(value + kKeyBias); };
    return (bias(chunk.y) << (2 * kKeyBits)) | (bias(chunk.z) << kKeyBits) | bias(chunk.x);
}

spatial3d::Cell3D VoxelVolume3D::getChunk(std::uint64_t key) noexcept {
    const auto take = [key](int shift) { return static_cast<int>((key >> shift) & ((std::uint64_t{1} << kKeyBits) - 1)) - kKeyBias; };
    return {take(0), take(2 * kKeyBits), take(kKeyBits)};
}

template <typename Keys> std::vector<spatial3d::Cell3D> VoxelVolume3D::sortChunks(const Keys& keys) {
    std::vector<std::uint64_t> sorted(keys.begin(), keys.end());
    std::ranges::sort(sorted);
    std::vector<spatial3d::Cell3D> cells;
    cells.reserve(sorted.size());
    for (const std::uint64_t key : sorted) {
        cells.push_back(getChunk(key));
    }

    return cells;
}

void VoxelVolume3D::check(const spatial3d::Cell3D& low, const spatial3d::Cell3D& high) {
    const std::array<std::pair<int, int>, 3> sides{{{low.x, high.x}, {low.y, high.y}, {low.z, high.z}}};
    std::uint64_t count = 1;
    for (const auto& [first, last] : sides) {
        if (first < -kMaxCell || last > kMaxCell || first > last) {
            throw std::invalid_argument(std::format("The voxels of a volume count from {} to {} along each axis, and a box of them runs from its lowest voxel to its highest one.", -kMaxCell, kMaxCell));
        }
        count = std::min(count, std::uint64_t{kMaxFill} + 1) * static_cast<std::uint64_t>(last - first + 1);
    }

    if (count > kMaxFill) {
        throw std::invalid_argument(std::format("One call fills up to {} voxels. Fill a larger box in parts.", kMaxFill));
    }
}

spatial3d::Cell3D VoxelVolume3D::getChunkOf(const spatial3d::Cell3D& cell) const noexcept {
    // clang-format off
    const auto divide = [this](int value) {
        return value / options.chunkSize - (value % options.chunkSize < 0 ? 1 : 0);
    };
    // clang-format on
    return {divide(cell.x), divide(cell.y), divide(cell.z)};
}

VoxelVolume3D::Block VoxelVolume3D::getBlock(const spatial3d::Cell3D& cell) const noexcept {
    const spatial3d::Cell3D chunk = getChunkOf(cell);
    const std::span<const Block> blocks = getChunkBlocks(chunk);
    if (blocks.empty()) {
        return kAir;
    }

    return blocks[getIndex(cell.x - chunk.x * options.chunkSize, cell.y - chunk.y * options.chunkSize, cell.z - chunk.z * options.chunkSize)];
}

std::span<const VoxelVolume3D::Block> VoxelVolume3D::getChunkBlocks(const spatial3d::Cell3D& chunk) const noexcept {
    const bool isInside = std::max({chunk.x, chunk.y, chunk.z}) < kKeyBias && std::min({chunk.x, chunk.y, chunk.z}) > -kKeyBias;
    const auto found = isInside ? chunks.find(getKey(chunk)) : chunks.end();
    if (found == chunks.end()) {
        return {};
    }

    return found->second.blocks;
}

template <typename Write> void VoxelVolume3D::change(const spatial3d::Cell3D& low, const spatial3d::Cell3D& high, const Write& write) {
    const spatial3d::Cell3D first = getChunkOf(low);
    const spatial3d::Cell3D last = getChunkOf(high);
    const int side = options.chunkSize;
    for (int layer = first.z; layer <= last.z; ++layer) {
        for (int row = first.y; row <= last.y; ++row) {
            for (int column = first.x; column <= last.x; ++column) {
                const spatial3d::Cell3D corner{column * side, row * side, layer * side};
                const Part part{
                    {std::max(low.x - corner.x, 0), std::max(low.y - corner.y, 0), std::max(low.z - corner.z, 0)},
                    {std::min(high.x - corner.x, side - 1), std::min(high.y - corner.y, side - 1), std::min(high.z - corner.z, side - 1)},
                };
                changeChunk({column, row, layer}, part, write);
            }
        }
    }

    refitReach();
}

template <typename Write> void VoxelVolume3D::changeChunk(const spatial3d::Cell3D& chunk, const Part& part, const Write& write) {
    const spatial3d::Cell3D corner{chunk.x * options.chunkSize, chunk.y * options.chunkSize, chunk.z * options.chunkSize};
    const std::uint64_t key = getKey(chunk);
    auto found = chunks.find(key);
    constexpr int kNone = std::numeric_limits<int>::max();
    Part changed{{kNone, kNone, kNone}, {-1, -1, -1}};
    for (int z = part.low.z; z <= part.high.z; ++z) {
        for (int y = part.low.y; y <= part.high.y; ++y) {
            for (int x = part.low.x; x <= part.high.x; ++x) {
                const std::size_t index = getIndex(x, y, z);
                const Block before = found == chunks.end() ? kAir : found->second.blocks[index];
                const Block after = write(spatial3d::Cell3D{corner.x + x, corner.y + y, corner.z + z}, before);
                if (after == before) {
                    continue;
                }

                if (found == chunks.end()) {
                    const auto side = static_cast<std::size_t>(options.chunkSize);
                    found = chunks.emplace(key, Chunk{std::vector<Block>(side * side * side, kAir), 0}).first;
                    growReach(chunk);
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
        removeChunk(chunk);
    }
}

void VoxelVolume3D::removeChunk(const spatial3d::Cell3D& chunk) {
    chunks.erase(getKey(chunk));
    const bool isInside = chunk.x > reach.low.x && chunk.x < reach.high.x && chunk.y > reach.low.y && chunk.y < reach.high.y && chunk.z > reach.low.z && chunk.z < reach.high.z;
    isReachStale = isReachStale || !isInside;
}

void VoxelVolume3D::growReach(const spatial3d::Cell3D& chunk) noexcept {
    if (chunks.size() == 1) {
        reach = {chunk, chunk};
        return;
    }

    reach.low = {std::min(reach.low.x, chunk.x), std::min(reach.low.y, chunk.y), std::min(reach.low.z, chunk.z)};
    reach.high = {std::max(reach.high.x, chunk.x), std::max(reach.high.y, chunk.y), std::max(reach.high.z, chunk.z)};
}

void VoxelVolume3D::refitReach() noexcept {
    if (!std::exchange(isReachStale, false) || chunks.empty()) {
        return;
    }

    const spatial3d::Cell3D first = getChunk(chunks.begin()->first);
    reach = {first, first};
    for (const auto& [key, chunk] : chunks) {
        const spatial3d::Cell3D cell = getChunk(key);
        reach.low = {std::min(reach.low.x, cell.x), std::min(reach.low.y, cell.y), std::min(reach.low.z, cell.z)};
        reach.high = {std::max(reach.high.x, cell.x), std::max(reach.high.y, cell.y), std::max(reach.high.z, cell.z)};
    }
}

void VoxelVolume3D::markChanged(const spatial3d::Cell3D& chunk, const Part& part) {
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

void VoxelVolume3D::setBlock(const spatial3d::Cell3D& cell, Block block) {
    fill(cell, cell, block);
}

void VoxelVolume3D::fill(const spatial3d::Cell3D& low, const spatial3d::Cell3D& high, Block block) {
    check(low, high);
    change(low, high, [block](const spatial3d::Cell3D&, Block) { return block; });
}

std::vector<int> VoxelVolume3D::findTops(const Ground& ground) const {
    if (ground.width < 1 || ground.depth < 1 || ground.heights.size() != static_cast<std::uint64_t>(ground.width) * static_cast<std::uint64_t>(ground.depth)) {
        throw std::invalid_argument("The ground of a voxel volume needs a width and a depth of at least one column and one height for each column.");
    }

    if (ground.layers.empty() || !std::ranges::all_of(ground.layers, [](const Layer& layer) { return layer.thickness >= 1; })) {
        throw std::invalid_argument("The ground of a voxel volume needs at least one layer, each at least one voxel thick.");
    }

    const spatial3d::Cell3D low{ground.x, ground.bottom, ground.z};
    check(low, low);

    // The tops count the voxels whose centers lie under the height of their column.
    std::vector<int> tops;
    tops.reserve(ground.heights.size());
    for (const float height : ground.heights) {
        const float top = std::floor(height / options.voxelSize + 0.5F) - 1.0F;
        if (!(std::fabs(top) <= static_cast<float>(kMaxCell))) {
            throw std::invalid_argument("The heights of the ground of a voxel volume must be finite and inside the volume.");
        }
        tops.push_back(static_cast<int>(top));
    }

    return tops;
}

std::optional<VoxelVolume3D::Part> VoxelVolume3D::getBox(const Ground& ground, std::span<const int> tops) {
    const int highest = *std::ranges::max_element(tops);
    if (highest < ground.bottom) {
        return std::nullopt;
    }

    const Part box{{ground.x, ground.bottom, ground.z}, {ground.x + ground.width - 1, highest, ground.z + ground.depth - 1}};
    check(box.low, box.high);
    return box;
}

void VoxelVolume3D::fillGround(const Ground& ground) {
    const std::vector<int> tops = findTops(ground);
    const std::optional<Part> box = getBox(ground, tops);
    if (!box) {
        return;
    }

    // clang-format off
    change(box->low, box->high, [&ground, &tops](const spatial3d::Cell3D& cell, Block before) {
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

void VoxelVolume3D::check(const Veins& veins) const {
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
}

void VoxelVolume3D::fillVeins(const Veins& veins) {
    check(veins);
    const math::Noise3D noise(veins.seed);

    // clang-format off
    change(veins.low, veins.high, [this, &veins, &noise](const spatial3d::Cell3D& cell, Block before) {
        const bool isKept = veins.replaces ? before != *veins.replaces : before == veins.block;
        if (isKept || noise.fractal(getCenter(cell) * veins.frequency, veins.fractal) <= veins.level) {
            return before;
        }

        return veins.block;
    });
    // clang-format on
}

VoxelVolume3D VoxelVolume3D::copyFor(const Ground& ground) const {
    const std::optional<Part> box = getBox(ground, findTops(ground));
    return box ? copyChunks(*box) : VoxelVolume3D(options);
}

VoxelVolume3D VoxelVolume3D::copyFor(const Veins& veins) const {
    check(veins);
    return copyChunks({veins.low, veins.high});
}

VoxelVolume3D VoxelVolume3D::copyChunks(const Part& box) const {
    const spatial3d::Cell3D first = getChunkOf(box.low);
    const spatial3d::Cell3D last = getChunkOf(box.high);
    VoxelVolume3D copy(options);
    for (int layer = first.z; layer <= last.z; ++layer) {
        for (int row = first.y; row <= last.y; ++row) {
            for (int column = first.x; column <= last.x; ++column) {
                const auto found = chunks.find(getKey({column, row, layer}));
                if (found != chunks.end()) {
                    copy.chunks.insert(*found);
                    copy.growReach({column, row, layer});
                }
            }
        }
    }

    return copy;
}

void VoxelVolume3D::merge(const VoxelVolume3D& copy, VoxelVolume3D&& filled) {
    if (copy.options.chunkSize != options.chunkSize || filled.options.chunkSize != options.chunkSize) {
        throw std::invalid_argument("A voxel volume takes the changes of its own copies alone, whose chunks have its size.");
    }

    const int last = options.chunkSize - 1;
    for (const spatial3d::Cell3D& chunk : sortChunks(filled.changes)) {
        const std::span<const Block> before = copy.getChunkBlocks(chunk);
        const std::span<const Block> after = filled.getChunkBlocks(chunk);
        if (std::ranges::equal(before, after)) {
            continue;
        }

        // A chunk that nothing changed since the copy comes over whole, so a large world costs the caller little.
        if (std::ranges::equal(getChunkBlocks(chunk), before)) {
            const Part sides = findSides(before, after);
            const auto found = filled.chunks.find(getKey(chunk));
            if (found == filled.chunks.end()) {
                markChanged(chunk, sides);
                removeChunk(chunk);
                continue;
            }

            chunks.insert_or_assign(found->first, std::move(found->second));
            growReach(chunk);
            markChanged(chunk, sides);
            continue;
        }

        // clang-format off
        const spatial3d::Cell3D corner{chunk.x * options.chunkSize, chunk.y * options.chunkSize, chunk.z * options.chunkSize};
        changeChunk(chunk, {{}, {last, last, last}}, [this, &before, &after, &corner](const spatial3d::Cell3D& cell, Block now) {
            const std::size_t index = getIndex(cell.x - corner.x, cell.y - corner.y, cell.z - corner.z);
            const Block old = before.empty() ? kAir : before[index];
            const Block fresh = after.empty() ? kAir : after[index];
            return now == old ? fresh : now;
        });
        // clang-format on
    }

    refitReach();
}

VoxelVolume3D::Part VoxelVolume3D::findSides(std::span<const Block> before, std::span<const Block> after) const {
    const int last = options.chunkSize - 1;
    // clang-format off
    const auto differs = [&](int x, int y, int z) {
        const std::size_t index = getIndex(x, y, z);
        return (before.empty() ? kAir : before[index]) != (after.empty() ? kAir : after[index]);
    };
    // clang-format on

    // A part from 1 to 0 reaches no side.
    Part sides{{1, 1, 1}, {0, 0, 0}};
    for (int second = 0; second <= last; ++second) {
        for (int first = 0; first <= last; ++first) {
            sides.low.x = differs(0, first, second) ? 0 : sides.low.x;
            sides.low.y = differs(first, 0, second) ? 0 : sides.low.y;
            sides.low.z = differs(first, second, 0) ? 0 : sides.low.z;
            sides.high.x = differs(last, first, second) ? last : sides.high.x;
            sides.high.y = differs(first, last, second) ? last : sides.high.y;
            sides.high.z = differs(first, second, last) ? last : sides.high.z;
        }
    }

    return sides;
}

std::vector<spatial3d::Cell3D> VoxelVolume3D::getChunks() const {
    std::vector<std::uint64_t> keys;
    keys.reserve(chunks.size());
    for (const auto& [key, chunk] : chunks) {
        keys.push_back(key);
    }

    return sortChunks(keys);
}

std::vector<spatial3d::Cell3D> VoxelVolume3D::takeChanges() {
    return sortChunks(std::exchange(changes, {}));
}

void VoxelVolume3D::setChunkBlocks(const spatial3d::Cell3D& chunk, std::span<const Block> blocks) {
    const auto side = static_cast<std::size_t>(options.chunkSize);
    if (blocks.size() != side * side * side) {
        throw std::invalid_argument(std::format("A chunk of this voxel volume holds {} blocks, but the list holds {}.", side * side * side, blocks.size()));
    }

    const int farthest = kMaxCell / options.chunkSize;
    if (std::max({chunk.x, chunk.y, chunk.z}) >= farthest || std::min({chunk.x, chunk.y, chunk.z}) <= -farthest) {
        throw std::invalid_argument(std::format("The chunks of this voxel volume count from {} to {} along each axis.", 1 - farthest, farthest - 1));
    }

    const spatial3d::Cell3D corner{chunk.x * options.chunkSize, chunk.y * options.chunkSize, chunk.z * options.chunkSize};
    const int last = options.chunkSize - 1;

    // clang-format off
    changeChunk(chunk, {{}, {last, last, last}}, [this, &blocks, &corner](const spatial3d::Cell3D& cell, Block) {
        return blocks[getIndex(cell.x - corner.x, cell.y - corner.y, cell.z - corner.z)];
    });
    // clang-format on
    refitReach();
}

VoxelVolume3D::Section::Section(const Options& chosen, const spatial3d::Cell3D& lowest, const spatial3d::Cell3D& sides) : options(chosen), first(lowest), size(sides), blocks((static_cast<std::size_t>(size.x) + 2) * (static_cast<std::size_t>(size.y) + 2) * (static_cast<std::size_t>(size.z) + 2), kAir) {}

VoxelVolume3D::Section VoxelVolume3D::copySection(const spatial3d::Cell3D& chunk) const {
    const int side = options.chunkSize;
    Section section(options, {chunk.x * side, chunk.y * side, chunk.z * side}, {side, side, side});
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

VoxelVolume3D::Section VoxelVolume3D::copySection(const Options& value, const Box& box) {
    check(value);
    const int border = box.isBordered ? 1 : 0;
    const spatial3d::Cell3D& size = box.size;
    const int smallest = 1 + 2 * border;
    if (size.x < smallest || size.y < smallest || size.z < smallest) {
        throw std::invalid_argument(std::format("A box of blocks needs at least {} along each axis, and it has {} by {} by {}.", smallest, size.x, size.y, size.z));
    }

    const std::size_t layer = static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y);
    if (box.blocks.size() % layer != 0 || box.blocks.size() / layer != static_cast<std::size_t>(size.z)) {
        throw std::invalid_argument(std::format("A box of {} by {} by {} blocks has {} of them. Give it one block for each place.", size.x, size.y, size.z, box.blocks.size()));
    }

    // The checked counts keep every size below the most voxels of a call, so the last voxel stays in the range of its number once the first one is near.
    const auto isNear = [](int first, int side) { return first >= -kMaxCell && first <= kMaxCell && first + side - 1 <= kMaxCell; };
    if (box.blocks.size() > kMaxFill || !isNear(box.first.x, size.x) || !isNear(box.first.y, size.y) || !isNear(box.first.z, size.z)) {
        throw std::invalid_argument(std::format("A box holds up to {} blocks, which lie at most {} blocks from the first one of the world.", kMaxFill, kMaxCell));
    }

    Section section(value, {box.first.x + border, box.first.y + border, box.first.z + border}, {size.x - 2 * border, size.y - 2 * border, size.z - 2 * border});
    const auto width = static_cast<std::size_t>(size.x);
    std::span<const Block> rest = box.blocks;
    for (int z = 0; z < size.z; ++z) {
        for (int y = 0; y < size.y; ++y) {
            std::ranges::copy(rest.first(width), section.blocks.begin() + static_cast<std::ptrdiff_t>(section.getIndex(-border, y - border, z - border)));
            rest = rest.subspan(width);
        }
    }

    return section;
}

math::Box3D VoxelVolume3D::getChunkBounds(const spatial3d::Cell3D& chunk) const noexcept {
    const int side = options.chunkSize;
    return {getCorner(options, {chunk.x * side, chunk.y * side, chunk.z * side}), getCorner(options, {(chunk.x + 1) * side, (chunk.y + 1) * side, (chunk.z + 1) * side})};
}

spatial3d::Cell3D VoxelVolume3D::getCellAt(math::Vec3 point) const noexcept {
    // clang-format off
    const auto find = [this](float place, float start) {
        constexpr auto kFarthest = static_cast<float>(kMaxCell);
        return static_cast<int>(std::clamp(std::floor((place - start) / options.voxelSize), -kFarthest, kFarthest));
    };
    // clang-format on
    return {find(point.x, options.origin.x), find(point.y, options.origin.y), find(point.z, options.origin.z)};
}

math::Vec3 VoxelVolume3D::getCenter(const spatial3d::Cell3D& cell) const noexcept {
    return options.origin + math::Vec3{static_cast<float>(cell.x) + 0.5F, static_cast<float>(cell.y) + 0.5F, static_cast<float>(cell.z) + 0.5F} * options.voxelSize;
}

std::optional<std::pair<double, double>> VoxelVolume3D::clip(const math::Ray3D& ray) const noexcept {
    const auto place = [this](float origin, int cell) { return static_cast<double>(origin) + static_cast<double>(cell) * static_cast<double>(options.voxelSize); };
    const int side = options.chunkSize;
    const std::array<double, 3> low{place(options.origin.x, reach.low.x * side - 1), place(options.origin.y, reach.low.y * side - 1), place(options.origin.z, reach.low.z * side - 1)};
    const std::array<double, 3> high{place(options.origin.x, (reach.high.x + 1) * side + 1), place(options.origin.y, (reach.high.y + 1) * side + 1), place(options.origin.z, (reach.high.z + 1) * side + 1)};
    const std::array<double, 3> origin{ray.origin.x, ray.origin.y, ray.origin.z};
    const std::array<double, 3> direction{ray.direction.x, ray.direction.y, ray.direction.z};
    double enter = 0.0;
    double leave = std::min(static_cast<double>(ray.length), static_cast<double>(std::numeric_limits<float>::max()));
    for (std::size_t axis = 0; axis < origin.size(); ++axis) {
        if (direction[axis] == 0.0) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis]) {
                return std::nullopt;
            }
            continue;
        }

        const double first = (low[axis] - origin[axis]) / direction[axis];
        const double second = (high[axis] - origin[axis]) / direction[axis];
        enter = std::max(enter, std::min(first, second));
        leave = std::min(leave, std::max(first, second));
    }

    return enter <= leave ? std::optional(std::pair(enter, leave)) : std::nullopt;
}

std::optional<VoxelVolume3D::Hit> VoxelVolume3D::raycast(const math::Ray3D& ray, std::span<const Block> skipped) const {
    if (chunks.empty() || !ray.origin.isFinite() || !ray.direction.isFinite() || std::isnan(ray.length)) {
        return std::nullopt;
    }

    const std::optional<std::pair<double, double>> range = clip(ray);
    if (!range) {
        return std::nullopt;
    }

    // The walk starts where the ray enters the box, and a far origin rounds away only in double precision.
    const auto [enter, leave] = *range;
    const auto start = [enter](float place, float direction, float origin) { return static_cast<float>(static_cast<double>(place) + static_cast<double>(direction) * enter - static_cast<double>(origin)); };
    const math::Vec3 entry{start(ray.origin.x, ray.direction.x, options.origin.x), start(ray.origin.y, ray.direction.y, options.origin.y), start(ray.origin.z, ray.direction.z, options.origin.z)};
    const math::Ray3D walk{entry, ray.direction, static_cast<float>(leave - enter)};
    std::optional<Hit> hit;

    // clang-format off
    spatial3d::GridRay3D::traverse(walk, {options.voxelSize, options.voxelSize, options.voxelSize}, [&](const spatial3d::Cell3D& cell, float walked, math::Vec3 normal) {
        const Block block = getBlock(cell);
        if (block == kAir || std::ranges::find(skipped, block) != skipped.end()) {
            return true;
        }

        const auto distance = static_cast<float>(enter + static_cast<double>(walked));
        hit = Hit{cell, block, options.origin + walk.at(walked), normal, distance, ray.fractionAt(distance)};
        return false;
    });
    // clang-format on
    return hit;
}

} // namespace haylen::procedural3d
