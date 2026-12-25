#include "gpu/SparseTiles.hpp"

#include <algorithm>
#include <bit>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

SparseTiles::SparseTiles(const ImageRules::Description& image, const Device::TileLayout& tiles) : layout(tiles) {
    std::size_t count = 0;
    for (int level = 0; level < image.mipLevels; ++level) {
        const ImageInfo::Extent extent = image.getLevelExtent(level);
        const bool tail = level >= layout.tailLevel;
        const int columns = tail ? 0 : (extent.width + layout.tileWidth - 1) / layout.tileWidth;
        const int rows = tail ? 0 : (extent.height + layout.tileHeight - 1) / layout.tileHeight;
        levels.push_back({.width = extent.width, .height = extent.height, .columns = columns, .rows = rows, .first = count});
        count += static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
    }

    bound.resize(count + 1);
}

void SparseTiles::checkPool(const Device::TilePoolDesc& desc, const Device::Capabilities& capabilities) {
    if (!capabilities.sparseImages || desc.tiles < 1) {
        throw ContractError(ContractError::Rule::Tiles);
    }
}

void SparseTiles::refuse() {
    throw ContractError(ContractError::Rule::Tiles);
}

// A tile of 65536 bytes is as square as its count of blocks allows, twice as wide as high where that count is no square.
Device::TileLayout SparseTiles::getStandardLayout(const Device::ImageDesc& desc) noexcept {
    const ImageInfo::Block block = ImageInfo::getBlock(desc.format);
    const int shift = std::countr_zero(Device::kTileBytes / block.bytes);
    Device::TileLayout layout{.tileWidth = block.width << ((shift + 1) / 2), .tileHeight = block.height << (shift / 2)};
    while (layout.tailLevel < desc.mipLevels) {
        const ImageInfo::Extent extent = ImageInfo::getLevelExtent(desc, layout.tailLevel);
        if (extent.width < layout.tileWidth || extent.height < layout.tileHeight) {
            layout.tailTiles = 1;
            break;
        }

        ++layout.tailLevel;
    }

    return layout;
}

int SparseTiles::change(const Device::TileBinding& binding, int free) {
    if (binding.mipLevel < 0 || binding.mipLevel >= static_cast<int>(levels.size()) || binding.mipLevel > layout.tailLevel) {
        throw ContractError(ContractError::Rule::Tiles);
    }

    // The tail counts as one tile in one column.
    const Level& level = levels[static_cast<std::size_t>(binding.mipLevel)];
    const bool tail = binding.mipLevel == layout.tailLevel;
    const int columns = tail ? 1 : level.columns;
    const int rows = tail ? 1 : level.rows;
    if (binding.x < 0 || binding.x >= columns || binding.y < 0 || binding.y >= rows) {
        throw ContractError(ContractError::Rule::Tiles);
    }

    const std::size_t place = getTile(binding.mipLevel, binding.x, binding.y);
    const int tiles = tail ? layout.tailTiles : 1;
    if (bound[place] == binding.bound || (binding.bound && tiles > free)) {
        throw ContractError(ContractError::Rule::Tiles);
    }

    const int taken = binding.bound ? tiles : -tiles;
    bound[place] = binding.bound;
    boundCount += taken;
    return taken;
}

std::size_t SparseTiles::getTile(int mipLevel, int x, int y) const noexcept {
    const Level& level = levels[static_cast<std::size_t>(mipLevel)];
    return level.first + static_cast<std::size_t>(y) * static_cast<std::size_t>(level.columns) + static_cast<std::size_t>(x);
}

ImageInfo::Extent SparseTiles::getTileExtent(int mipLevel, int x, int y) const noexcept {
    const Level& level = levels[static_cast<std::size_t>(mipLevel)];
    return {.width = std::min(layout.tileWidth, level.width - x * layout.tileWidth), .height = std::min(layout.tileHeight, level.height - y * layout.tileHeight), .depth = 1};
}

bool SparseTiles::isWhole(int start, int length, int tile, int side) noexcept {
    const int end = start + length;
    return start % tile == 0 && (end % tile == 0 || end == side);
}

void SparseTiles::checkWrite(const Device::ImageWrite& write) const {
    const Device::Region& region = write.region;
    const Level& level = levels[static_cast<std::size_t>(write.mipLevel)];
    if (write.mipLevel >= layout.tailLevel) {
        if (region.width != level.width || region.height != level.height || !bound.back()) {
            throw ContractError(ContractError::Rule::ImageWrite);
        }

        return;
    }

    if (!isWhole(region.x, region.width, layout.tileWidth, level.width) || !isWhole(region.y, region.height, layout.tileHeight, level.height)) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }

    for (int row = region.y / layout.tileHeight; row * layout.tileHeight < region.y + region.height; ++row) {
        const std::size_t first = level.first + static_cast<std::size_t>(row) * static_cast<std::size_t>(level.columns);
        for (int column = region.x / layout.tileWidth; column * layout.tileWidth < region.x + region.width; ++column) {
            if (!bound[first + static_cast<std::size_t>(column)]) {
                throw ContractError(ContractError::Rule::ImageWrite);
            }
        }
    }
}

} // namespace haylen::gpu
