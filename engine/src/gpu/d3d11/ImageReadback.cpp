#include "gpu/d3d11/ImageReadback.hpp"

#include <cstddef>
#include <span>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "gpu/PixelConverter.hpp"

namespace haylen::gpu::d3d11 {

ImageReadback::ImageReadback(StagingCopy copy, Device::PixelFormat pixelFormat, Device::ReadbackLayout pixelLayout, int imageWidth, int imageHeight) : staging(std::move(copy)), format(pixelFormat), layout(pixelLayout), width(imageWidth), height(imageHeight) {}

std::optional<std::vector<std::uint8_t>> ImageReadback::poll() {
    if (delivered) {
        return std::nullopt;
    }

    const std::optional<D3D11_MAPPED_SUBRESOURCE> mapped = staging.map("The GPU could not hand over the pixels of a render target.");
    if (!mapped) {
        return std::nullopt;
    }

    const std::size_t rowBytes = ImageInfo::getRowBytes(format, width);
    const std::size_t pixelRow = static_cast<std::size_t>(width) * PixelConverter::getPixelBytes(layout);
    std::vector<std::uint8_t> pixels(pixelRow * static_cast<std::size_t>(height));
    for (int row = 0; row < height; ++row) {
        const auto* source = static_cast<const std::byte*>(mapped->pData) + static_cast<std::size_t>(row) * mapped->RowPitch;
        PixelConverter::convertRow(format, layout, {source, rowBytes}, std::span(pixels).subspan(static_cast<std::size_t>(row) * pixelRow, pixelRow));
    }

    staging.unmap();
    delivered = true;
    return pixels;
}

} // namespace haylen::gpu::d3d11
