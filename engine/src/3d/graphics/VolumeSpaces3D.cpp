#include "3d/graphics/VolumeSpaces3D.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace haylen::graphics3d {

void VolumeSpaces3D::build(const VolumeData3D& data, const VolumeTransfer3D& transfer, const Reach& reach) {
    constexpr std::uint8_t kFar = std::numeric_limits<std::uint8_t>::max();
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
    const int turn = backward ? -1 : 1;
    const auto isInside = [](int place, int count) { return place >= 0 && place < count; };
    const auto getPlace = [&counts](int x, int y, int z) { return static_cast<std::size_t>((z * counts.height + y) * counts.width + x); };
    const int all = counts.width * counts.height * counts.depth;
    for (int step = 0; step < all; ++step) {
        const int place = backward ? all - 1 - step : step;
        const int x = place % counts.width;
        const int y = place / counts.width % counts.height;
        const int z = place / counts.width / counts.height;
        std::uint8_t& distance = distances[static_cast<std::size_t>(place)];

        // The 13 neighbors that the pass went through before this one, which are the first 13 of the 27 cells around it.
        constexpr int kNeighbors = 13;
        for (int neighbor = 0; neighbor < kNeighbors && distance > 0; ++neighbor) {
            const int nearX = x + (neighbor % 3 - 1) * turn;
            const int nearY = y + (neighbor / 3 % 3 - 1) * turn;
            const int nearZ = z + (neighbor / 9 - 1) * turn;
            if (isInside(nearX, counts.width) && isInside(nearY, counts.height) && isInside(nearZ, counts.depth)) {
                const std::uint8_t nearest = distances[getPlace(nearX, nearY, nearZ)];
                distance = static_cast<std::uint8_t>(std::min<int>(distance, nearest + 1));
            }
        }
    }
}

} // namespace haylen::graphics3d
