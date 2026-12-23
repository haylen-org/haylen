#include "3d/graphics/VolumeSpaces3D.hpp"

#include <algorithm>
#include <array>

namespace haylen::graphics3d {

void VolumeSpaces3D::build(const VolumeData3D& data, const VolumeTransfer3D& transfer, const Reach& reach) {
    const std::span<const math::FloatRange> blocks = data.getBlocks();
    const float scale = 1.0F / (reach.window.max - reach.window.min);
    const float kept = 1.0F - reach.noise;
    distances.resize(blocks.size());
    empty = true;
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        // Noise moves a value toward 0 by at most its share.
        const math::FloatRange& block = blocks[index];
        const float lowest = std::min(block.min, block.min * kept);
        const float highest = std::max(block.max, block.max * kept);
        const bool shows = transfer.isShowing({.min = (lowest - reach.window.min) * scale, .max = (highest - reach.window.min) * scale});
        distances[index] = shows ? 0 : kFar;
        empty = empty && !shows;
    }

    if (!empty) {
        spread(data.getBlockCounts(), false);
        spread(data.getBlockCounts(), true);
    }
}

void VolumeSpaces3D::spread(const VolumeData3D::Size& counts, bool backward) {
    const auto width = static_cast<std::size_t>(counts.width);
    for (int slice = 0; slice < counts.depth; ++slice) {
        const int z = backward ? counts.depth - 1 - slice : slice;
        for (int line = 0; line < counts.height; ++line) {
            const int y = backward ? counts.height - 1 - line : line;
            gatherRows(counts, y, z, backward);

            std::uint8_t* const row = distances.data() + getRow(counts, y, z);
            for (std::size_t x = 0; x < width; ++x) {
                const std::uint8_t near = std::min({nearest[x], nearest[x + 1], nearest[x + 2]});
                row[x] = std::min(row[x], static_cast<std::uint8_t>(near + 1));
            }

            // Along the row, each block follows the one before it.
            std::uint8_t last = kFar - 1;
            for (std::size_t step = 0; step < width; ++step) {
                std::uint8_t& distance = row[backward ? width - 1 - step : step];
                distance = std::min(distance, static_cast<std::uint8_t>(last + 1));
                last = std::min<std::uint8_t>(distance, kFar - 1);
            }
        }
    }
}

void VolumeSpaces3D::gatherRows(const VolumeData3D::Size& counts, int y, int z, bool backward) {
    const auto width = static_cast<std::size_t>(counts.width);
    const int before = backward ? 1 : -1;
    const std::array<std::array<int, 2>, 4> rows{{{y + before, z}, {y - 1, z + before}, {y, z + before}, {y + 1, z + before}}};
    nearest.assign(width + 2, kFar - 1);
    for (const auto& [rowY, rowZ] : rows) {
        if (rowY < 0 || rowY >= counts.height || rowZ < 0 || rowZ >= counts.depth) {
            continue;
        }

        const std::uint8_t* const row = distances.data() + getRow(counts, rowY, rowZ);
        for (std::size_t x = 0; x < width; ++x) {
            nearest[x + 1] = std::min(nearest[x + 1], row[x]);
        }
    }
}

std::size_t VolumeSpaces3D::getRow(const VolumeData3D::Size& counts, int y, int z) noexcept {
    return static_cast<std::size_t>(z * counts.height + y) * static_cast<std::size_t>(counts.width);
}

} // namespace haylen::graphics3d
