#include "graphics/SparseTexture.hpp"

#include <algorithm>
#include <utility>

#include "gpu/ImageInfo.hpp"

namespace haylen::graphics {

std::shared_ptr<SparseTexture> SparseTexture::make(const gpu::Device& gpu, std::shared_ptr<const TextureStream> source) {
    if (!source->hasRows()) {
        return nullptr;
    }

    const gpu::Device::ImageDesc shape{.width = source->getWidth(), .height = source->getHeight(), .mipLevels = source->getLevelCount(), .format = source->getSmallLevels().getFormat(), .kind = gpu::Device::ImageKind::Sparse};
    const gpu::Device::TileLayout layout = gpu.getTileLayout(shape);
    if (!layout.isValid() || layout.tailLevel < 1 || layout.tailLevel >= shape.mipLevels) {
        return nullptr;
    }

    const int columns = (shape.width + layout.tileWidth - 1) / layout.tileWidth;
    const int rows = (shape.height + layout.tileHeight - 1) / layout.tileHeight;
    return columns * rows >= kFewestTiles ? std::make_shared<SparseTexture>(std::move(source), shape, layout) : nullptr;
}

SparseTexture::SparseTexture(std::shared_ptr<const TextureStream> source, const gpu::Device::ImageDesc& shape, const gpu::Device::TileLayout& tileLayout) : stream(std::move(source)), desc(shape), layout(tileLayout), tiles(tileLayout, shape.width, shape.height) {
    loading.resize(tiles.getCount());
}

gpu::Device::ImageDesc SparseTexture::describe(gpu::Device::TilePool pool) const noexcept {
    gpu::Device::ImageDesc described = desc;
    described.tilePool = pool;
    described.label = stream->getFile();
    return described;
}

void SparseTexture::clear() noexcept {
    image.reset();
    tiles.clear();
    loading.assign(loading.size(), false);
    shown = false;
    taken = 0;
}

std::vector<std::uint8_t> SparseTexture::readTail() const {
    return stream->read(layout.tailLevel);
}

std::vector<SparseTexture::Pixels> SparseTexture::decodeTail(std::span<const std::uint8_t> stored) const {
    const TextureImage small = stream->decode(stored);
    std::vector<Pixels> decoded;
    int level = layout.tailLevel;
    for (const std::vector<std::byte>& bytes : small.getFileLevels()) {
        const gpu::ImageInfo::Extent extent = gpu::ImageInfo::getLevelExtent(desc, level);
        decoded.push_back({.level = level, .region = {.width = extent.width, .height = extent.height}, .bytes = bytes});
        ++level;
    }

    return decoded;
}

SparseTexture::Rows SparseTexture::getRows(int level, int row) const noexcept {
    const int each = layout.tileHeight / gpu::ImageInfo::getBlock(desc.format).height;
    const int count = gpu::ImageInfo::getRowCount(desc.format, gpu::ImageInfo::getLevelExtent(desc, level).height);
    return {.first = row * each, .count = std::min(each, count - row * each)};
}

std::vector<std::uint8_t> SparseTexture::readRow(int level, int row) const {
    const Rows rows = getRows(level, row);
    return stream->readRows(level, rows.first, rows.count);
}

// The rows of blocks run over the whole width of the level, so each tile gathers its part of every one.
std::vector<SparseTexture::Pixels> SparseTexture::decodeRow(int level, int row, std::span<const std::size_t> places, std::span<const std::uint8_t> stored) const {
    const Rows rows = getRows(level, row);
    const std::vector<std::byte> plain = stream->decodeRows(level, rows.first, rows.count, stored);
    const gpu::ImageInfo::Extent extent = gpu::ImageInfo::getLevelExtent(desc, level);
    const std::size_t rowBytes = gpu::ImageInfo::getRowBytes(desc.format, extent.width);
    std::vector<Pixels> decoded;
    decoded.reserve(places.size());
    for (const std::size_t place : places) {
        const int left = tiles.getTile(place).column * layout.tileWidth;
        const int top = row * layout.tileHeight;
        Pixels& pixels = decoded.emplace_back(Pixels{.level = level, .region = {.x = left, .y = top, .width = std::min(layout.tileWidth, extent.width - left), .height = std::min(layout.tileHeight, extent.height - top)}});
        const std::size_t partBytes = gpu::ImageInfo::getRowBytes(desc.format, pixels.region.width);
        const std::size_t offset = gpu::ImageInfo::getRowBytes(desc.format, left);
        pixels.bytes.resize(partBytes * static_cast<std::size_t>(rows.count));
        for (std::size_t line = 0; line < static_cast<std::size_t>(rows.count); ++line) {
            std::ranges::copy(std::span(plain).subspan(line * rowBytes + offset, partBytes), pixels.bytes.begin() + static_cast<std::ptrdiff_t>(line * partBytes));
        }
    }

    return decoded;
}

} // namespace haylen::graphics
