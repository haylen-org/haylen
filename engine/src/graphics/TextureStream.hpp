#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/KtxLevels.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/StreamedResource.hpp"
#include "haylen/graphics/TextureImage.hpp"

namespace haylen::graphics {

// Where a streamed texture takes its mip levels from: the file, the small levels, which stay in memory, and the memory that the texture takes from each level it may start at. It never changes once it is made, so workers read through it while the frame thread plans.
class TextureStream final {
  public:
    // The longest side of the largest of the small levels, which a texture always holds.
    static constexpr int kSmallSide = 64;

    // Reads the small levels of a KTX2 file, or returns nothing for a file of another format and for one without larger levels. Throws as `KtxTexture::read` does.
    [[nodiscard]] static std::shared_ptr<const TextureStream> open(std::shared_ptr<io::PackageReader> source, std::uint64_t offset, std::uint64_t length, const gpu::Device::Capabilities& device, std::string_view file, TextureImage::Sampling sampling);

    TextureStream(KtxLevels source, const gpu::Device::Capabilities& capabilities, std::string_view label, TextureImage::Sampling mode, int small);

    [[nodiscard]] int getWidth() const noexcept {
        return levels.getWidth();
    }
    [[nodiscard]] int getHeight() const noexcept {
        return levels.getHeight();
    }

    // The slices of a volume, and 0 for a texture of another kind.
    [[nodiscard]] int getDepth() const noexcept {
        return levels.getDepth();
    }
    [[nodiscard]] int getLevelCount() const noexcept {
        return levels.getCount();
    }
    [[nodiscard]] const std::string& getFile() const noexcept {
        return file;
    }

    // The levels that the image may start at from the whole texture down, whose last one is the first of the small levels.
    [[nodiscard]] std::span<const StreamedResource::Start> getStarts() const noexcept {
        return starts;
    }
    [[nodiscard]] const TextureImage& getSmallLevels() const noexcept {
        return smallLevels;
    }

    // Reads the bytes of the levels from the one named on, on a worker of the I/O pool, and decodes them, on one of the task pool.
    [[nodiscard]] std::vector<std::uint8_t> read(int level) const {
        return levels.read(level);
    }
    [[nodiscard]] TextureImage decode(std::span<const std::uint8_t> encoded) const;

    // Whether the levels are in the format that the GPU takes and hand out rows of blocks alone, which only a stream for a device with sparse images looks for, and those rows, read and decoded as `read` and `decode` do.
    [[nodiscard]] bool hasRows() const noexcept {
        return rows;
    }
    [[nodiscard]] std::vector<std::uint8_t> readRows(int level, int first, int count) const {
        return levels.readRows(level, first, count);
    }
    [[nodiscard]] std::vector<std::byte> decodeRows(int level, int first, int count, std::span<const std::uint8_t> stored) const {
        return levels.decodeRows(level, first, count, stored);
    }

    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept {
        return levels.isWaiting(offset);
    }

  private:
    [[nodiscard]] static int findSmall(const KtxLevels& source) noexcept;

    KtxLevels levels;
    gpu::Device::Capabilities device;
    std::string file;
    TextureImage::Sampling sampling;
    TextureImage smallLevels;
    bool rows = false;
    std::vector<StreamedResource::Start> starts;
};

} // namespace haylen::graphics
