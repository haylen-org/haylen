#pragma once

#include <cstddef>
#include <vector>

#include "gpu/ImageRules.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The tiles of a sparse image that hold memory of its pool, which every device with sparse images counts and checks the same way.
class SparseTiles final {
  public:
    SparseTiles(const ImageRules::Description& image, const Device::TileLayout& tiles);

    // Throws `ContractError` of the rule `Tiles` for a pool on a device without sparse images or without a tile.
    static void checkPool(const Device::TilePoolDesc& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Tiles` for a pool or a binding on a device that has no sparse images.
    [[noreturn]] static void refuse();

    // The layout of an image in the standard tiles of its format, which every device but Metal takes, whose tail starts at the first mip level smaller than a tile and takes one tile.
    [[nodiscard]] static Device::TileLayout getStandardLayout(const Device::ImageDesc& desc) noexcept;

    // Takes a binding into the image and returns how many tiles of the pool it takes, or gives back with a number below 0. Throws `ContractError` of the rule `Tiles` for a tile outside the image, a level of the tail besides its first one, a tile that already is as the binding asks and more tiles than the pool has free.
    [[nodiscard]] int change(const Device::TileBinding& binding, int free);

    // Throws `ContractError` of the rule `ImageWrite` for a region that cuts a tile or reaches one without memory. A level of the tail takes its pixels whole.
    void checkWrite(const Device::ImageWrite& write) const;

    // How many tiles of the pool the image holds.
    [[nodiscard]] int getBoundCount() const noexcept {
        return boundCount;
    }
    [[nodiscard]] const Device::TileLayout& getLayout() const noexcept {
        return layout;
    }

  private:
    // The size of a mip level with its tiles, none in the tail, and where they start among those of the image.
    struct Level {
        int width = 0;
        int height = 0;
        int columns = 0;
        int rows = 0;
        std::size_t first = 0;
    };

    // Whether a span of pixels starts at a tile and ends at one or at the edge of the level.
    [[nodiscard]] static bool isWhole(int start, int length, int tile, int side) noexcept;

    Device::TileLayout layout{};
    std::vector<Level> levels;

    // One for each tile of the levels before the tail, and the last one for the tail.
    std::vector<bool> bound;
    int boundCount = 0;
};

} // namespace haylen::gpu
