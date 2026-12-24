#include "graphics/ImageWriteQueue.hpp"

#include <algorithm>

namespace haylen::graphics {

void ImageWriteQueue::add(const gpu::Device::ImageWrite& write) {
    // The parts that a cut leaves join the end of the list, where they meet no pixel of this write.
    const gpu::Device::Region& region = write.region;
    for (std::size_t index = writes.size(); index-- > 0;) {
        const gpu::Device::ImageWrite& earlier = writes[index];
        const gpu::Device::Region& other = earlier.region;
        const bool shares = earlier.image == write.image && earlier.mipLevel == write.mipLevel && earlier.layer == write.layer;
        const bool meets = region.x < other.x + other.width && other.x < region.x + region.width && region.y < other.y + other.height && other.y < region.y + region.height;
        if (shares && meets) {
            cut(index, region);
        }
    }

    const std::span<std::byte> copy = keep(write.pixels.size());
    std::ranges::copy(write.pixels, copy.begin());
    writes.push_back(write);
    writes.back().pixels = copy;
}

void ImageWriteQueue::drop(gpu::Device::Image image) noexcept {
    std::erase_if(writes, [image](const gpu::Device::ImageWrite& write) { return write.image == image; });
}

void ImageWriteQueue::clear() noexcept {
    writes.clear();
    pixels.resize(kept);
    kept = 0;
}

std::span<std::byte> ImageWriteQueue::keep(std::size_t size) {
    if (kept == pixels.size()) {
        pixels.emplace_back();
    }

    std::vector<std::byte>& room = pixels[kept++];
    room.resize(size);
    return room;
}

void ImageWriteQueue::cut(std::size_t index, const gpu::Device::Region& region) {
    const gpu::Device::ImageWrite write = writes[index];
    writes.erase(writes.begin() + static_cast<std::ptrdiff_t>(index));

    const gpu::Device::Region& whole = write.region;
    const int right = whole.x + whole.width;
    const int bottom = whole.y + whole.height;
    const int cutLeft = std::max(whole.x, region.x);
    const int cutRight = std::min(right, region.x + region.width);
    const int cutTop = std::max(whole.y, region.y);
    const int cutBottom = std::min(bottom, region.y + region.height);
    const std::size_t rowBytes = write.pixels.size() / static_cast<std::size_t>(whole.height);

    if (cutTop > whole.y) {
        const int rows = cutTop - whole.y;
        writes.push_back(write);
        writes.back().region.height = rows;
        writes.back().pixels = write.pixels.first(rowBytes * static_cast<std::size_t>(rows));
    }

    if (bottom > cutBottom) {
        const int rows = bottom - cutBottom;
        writes.push_back(write);
        writes.back().region.y = cutBottom;
        writes.back().region.height = rows;
        writes.back().pixels = write.pixels.last(rowBytes * static_cast<std::size_t>(rows));
    }

    if (cutLeft > whole.x) {
        addColumns(write, {.x = whole.x, .y = cutTop, .width = cutLeft - whole.x, .height = cutBottom - cutTop});
    }

    if (right > cutRight) {
        addColumns(write, {.x = cutRight, .y = cutTop, .width = right - cutRight, .height = cutBottom - cutTop});
    }
}

void ImageWriteQueue::addColumns(const gpu::Device::ImageWrite& write, const gpu::Device::Region& part) {
    const std::size_t rowBytes = write.pixels.size() / static_cast<std::size_t>(write.region.height);
    const std::size_t pixelBytes = rowBytes / static_cast<std::size_t>(write.region.width);
    const std::size_t left = pixelBytes * static_cast<std::size_t>(part.x - write.region.x);
    const std::size_t width = pixelBytes * static_cast<std::size_t>(part.width);
    const std::span<std::byte> copy = keep(width * static_cast<std::size_t>(part.height));
    for (int row = 0; row < part.height; ++row) {
        const std::size_t source = rowBytes * static_cast<std::size_t>(part.y - write.region.y + row);
        std::ranges::copy(write.pixels.subspan(source + left, width), copy.begin() + static_cast<std::ptrdiff_t>(width * static_cast<std::size_t>(row)));
    }

    writes.push_back(write);
    writes.back().region = part;
    writes.back().pixels = copy;
}

} // namespace haylen::graphics
