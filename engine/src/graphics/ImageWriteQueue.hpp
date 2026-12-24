#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

// The writes of plugins into their dynamic images, which wait for the one call that a frame has for the images it writes. The pixels of a call live only for the call, so the queue keeps copies of them. A device takes each pixel once in a call, so where two writes reach the same pixels the later one keeps them and the earlier one keeps the parts around it.
class ImageWriteQueue final {
  public:
    // Adds a write whose region lies inside its image and whose pixels fill it.
    void add(const gpu::Device::ImageWrite& write);

    // Drops the writes into an image that goes.
    void drop(gpu::Device::Image image) noexcept;

    // Lets go of the writes once the frame took them. The storage of this frame stays for the next one, and that of the frames before it goes.
    void clear() noexcept;

    [[nodiscard]] std::span<const gpu::Device::ImageWrite> getWrites() const noexcept {
        return writes;
    }

  private:
    [[nodiscard]] std::span<std::byte> keep(std::size_t size);

    // Leaves the parts of a write outside the region: the whole rows above and below it, which lie together in the pixels of the write, and the rest of the rows on its left and on its right, which take copies.
    void cut(std::size_t index, const gpu::Device::Region& region);
    void addColumns(const gpu::Device::ImageWrite& write, const gpu::Device::Region& part);

    std::vector<gpu::Device::ImageWrite> writes;
    std::vector<std::vector<std::byte>> pixels;
    std::size_t kept = 0;
};

} // namespace haylen::graphics
