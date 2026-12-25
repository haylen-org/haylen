#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "graphics/TextureStream.hpp"
#include "graphics/TextureTiles.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {

// The sparse image of a streamed texture, whose tiles hold memory only where the draws of the last frames sampled it. It exists beside the image of the levels, once a surface asked for tiles.
class SparseTexture final {
  public:
    // Pixels of a level on their way to the image.
    struct Pixels {
        int level = 0;
        gpu::Device::Region region{};
        std::vector<std::byte> bytes{};
    };

    // Makes the sparse side of a stream that hands out parts of its levels, or returns null for a texture that the device does not make sparse, for one whose largest level takes fewer than `kFewestTiles` and for one without a tail of small levels after it.
    [[nodiscard]] static std::shared_ptr<SparseTexture> make(const gpu::Device& gpu, std::shared_ptr<const TextureStream> source);

    SparseTexture(std::shared_ptr<const TextureStream> source, const gpu::Device::ImageDesc& shape, const gpu::Device::TileLayout& tileLayout);

    [[nodiscard]] TextureTiles& getTiles() noexcept {
        return tiles;
    }
    [[nodiscard]] const TextureTiles& getTiles() const noexcept {
        return tiles;
    }
    [[nodiscard]] const std::string& getFile() const noexcept {
        return stream->getFile();
    }
    [[nodiscard]] int getTailLevel() const noexcept {
        return layout.tailLevel;
    }
    [[nodiscard]] int getTailTiles() const noexcept {
        return layout.tailTiles;
    }

    // The description of the image, which takes its tiles from the pool.
    [[nodiscard]] gpu::Device::ImageDesc describe(gpu::Device::TilePool pool) const noexcept;

    // Read the pixels of the tail, or those of tiles of one row of a level, on workers: `read` on the I/O pool and `decode` on the task pool.
    [[nodiscard]] std::vector<std::uint8_t> readTail() const;
    [[nodiscard]] std::vector<Pixels> decodeTail(std::span<const std::uint8_t> stored) const;
    [[nodiscard]] std::vector<std::uint8_t> readRow(int level, int row) const;
    [[nodiscard]] std::vector<Pixels> decodeRow(int level, int row, std::span<const std::size_t> places, std::span<const std::uint8_t> stored) const;

    // Whether the pool has room for the texture at all, without which its draws ask for levels. The frame thread changes it while several threads ask.
    [[nodiscard]] bool isUsable() const noexcept {
        return usable.load(std::memory_order_relaxed);
    }
    void setUsable(bool value) noexcept {
        usable.store(value, std::memory_order_relaxed);
    }

    // Brings the texture back to the state without an image.
    void clear() noexcept;

    GpuObject<gpu::Device::Image> image;

    // Whether the tail is there, so draws sample the image, and whether its file failed, so nothing loads anymore.
    bool shown = false;
    bool failed = false;

    // The tiles on their way, and how many tiles of the pool the texture holds with those, the tail among them.
    std::vector<bool> loading;
    int taken = 0;

  private:
    static constexpr int kFewestTiles = 64;

    // The rows of blocks of a level that a row of tiles covers.
    struct Rows {
        int first = 0;
        int count = 0;
    };

    [[nodiscard]] Rows getRows(int level, int row) const noexcept;

    std::shared_ptr<const TextureStream> stream;
    gpu::Device::ImageDesc desc{};
    gpu::Device::TileLayout layout{};
    TextureTiles tiles;
    std::atomic<bool> usable{true};
};

} // namespace haylen::graphics
