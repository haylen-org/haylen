#pragma once

#include <cstdint>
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
    // Every distance is at most one more than that of a neighbor, so a pass from each end of the grid finds them all.
    void spread(const VolumeData3D::Size& counts, bool backward);

    std::vector<std::uint8_t> distances;
    bool empty = true;
};

} // namespace haylen::graphics3d
