#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "3d/graphics/VolumeTransfer3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/math/FloatRange.hpp"

namespace haylen::graphics3d {

// The empty space of a volume: for each block of its data, how many blocks away the nearest one lies that shows something, 0 for one that does itself, which lets a ray jump over the blocks between them. It follows the transfer function and the window without reading the values again.
class VolumeSpaces3D final {
  public:
    // How the values of the data reach the window of the transfer function: the values at its ends, and the largest share of a value that noise takes away.
    struct Reach {
        math::FloatRange window{0.0F, 1.0F};
        float noise = 0.0F;
    };

    void build(const VolumeData3D& data, const VolumeTransfer3D& transfer, const Reach& reach);

    // Whether every block shows nothing, so the volume draws nothing at all.
    [[nodiscard]] bool isEmpty() const noexcept {
        return empty;
    }

    // One byte for each block, in the order of the blocks of the data.
    [[nodiscard]] std::span<const std::uint8_t> getDistances() const noexcept {
        return distances;
    }

  private:
    // The distance of a block that no block that shows has reached yet.
    static constexpr std::uint8_t kFar = std::numeric_limits<std::uint8_t>::max();

    // Every distance is at most one more than that of a neighbor, so a pass from each end of the grid finds them all.
    void spread(const VolumeData3D::Size& counts, bool backward);

    // Takes the smallest distance at each place of the four rows beside a row that its pass went through before it, so whole rows compare at once while a person drags the window.
    void gatherRows(const VolumeData3D::Size& counts, int y, int z, bool backward);

    // The place of the first block of a row.
    [[nodiscard]] static std::size_t getRow(const VolumeData3D::Size& counts, int y, int z) noexcept;

    std::vector<std::uint8_t> distances;

    // The distances that `gatherRows` found, with a far one past each end of the row.
    std::vector<std::uint8_t> nearest;
    bool empty = true;
};

} // namespace haylen::graphics3d
