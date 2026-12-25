#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/SeekableFrames.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::graphics {

// The mip levels of a KTX2 file that a reader hands out by ranges, so a texture takes its small levels without the bytes of the large ones. The file lies anywhere among the bytes of the reader, such as in the binary chunk of a GLB file.
class KtxLevels final {
  public:
    // Reads the header and the level index of the file, checking them against its size, or returns nothing for a file of another format. Throws `std::runtime_error` for a file that is damaged or declares a side longer than the largest one, with the name of the file, and what the reader throws.
    [[nodiscard]] static std::optional<KtxLevels> open(std::shared_ptr<io::PackageReader> source, std::uint64_t offset, std::uint64_t length, int maxSide, std::string_view file);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // The slices of a volume, and 0 for a texture of another kind.
    [[nodiscard]] int getDepth() const noexcept {
        return depth;
    }
    [[nodiscard]] int getCount() const noexcept {
        return static_cast<int>(levels.size());
    }

    // Whether a texture may hold the levels from this one on alone. The GPUs that take only whole blocks in the first level of a compressed texture refuse one that starts at a level whose side cuts a block.
    [[nodiscard]] bool canStart(int level) const noexcept;

    // Reads the levels from the one named to the smallest and returns them as a KTX2 file of its own, whose first level is the one named. Several threads may read at once. Throws as `open` does.
    [[nodiscard]] std::vector<std::uint8_t> read(int first) const;

    // Finds out where the rows of blocks of every level lie, and returns whether the file hands them out in parts of at most `KtxWriter::kFrameRows` rows: a flat texture in a format of the GPU, stored plain or in frames of Zstandard of their own. Throws as `open` does.
    [[nodiscard]] bool openRows();

    // Reads the bytes that hold rows of blocks of a level, and turns them into the rows alone, tightly packed as the GPU takes them. Several threads may do either at once. They need `openRows` and throw as `open` does.
    [[nodiscard]] std::vector<std::uint8_t> readRows(int level, int first, int count) const;
    [[nodiscard]] std::vector<std::byte> decodeRows(int level, int first, int count, std::span<const std::uint8_t> stored) const;

    // The format of the GPU that the file holds, or none for a file of Basis Universal.
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getFormat() const noexcept {
        return format;
    }

    // Whether the bytes at an offset of the reader have not arrived yet, on a platform whose reads cannot wait.
    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept;

  private:
    struct Level {
        std::uint64_t offset = 0;
        std::uint64_t length = 0;
        std::uint64_t plainLength = 0;
        std::vector<SeekableFrames::Frame> frames{};
    };

    // How the supercompression global data describes the images of the levels: a header, and after it one record for each image, the images of the largest level first.
    struct Records {
        std::size_t header = 0;
        std::size_t bytes = 0;
    };

    // The places of the fields of the header.
    static constexpr std::size_t kFormatField = 12;
    static constexpr std::size_t kWidthField = 20;
    static constexpr std::size_t kHeightField = 24;
    static constexpr std::size_t kDepthField = 28;
    static constexpr std::size_t kLayersField = 32;
    static constexpr std::size_t kFacesField = 36;
    static constexpr std::size_t kLevelsField = 40;
    static constexpr std::size_t kSchemeField = 44;
    static constexpr std::size_t kDescriptorField = 48;
    static constexpr std::size_t kValuesField = 56;
    static constexpr std::size_t kGlobalField = 64;

    // The most bytes of the descriptor of the format, far past the 60 that the formats of Haylen take, and the place of its color model.
    static constexpr std::uint32_t kMaxDescriptorBytes = 4096;
    static constexpr std::size_t kModelField = 12;

    // The color models and the supercompression schemes of Basis Universal.
    static constexpr std::uint8_t kEtc1sModel = 163;
    static constexpr std::uint8_t kUastcHdr6x6Model = 168;
    static constexpr std::uint32_t kBasisLzScheme = 1;
    static constexpr std::uint32_t kUastcHdr6x6Scheme = 4;

    static constexpr std::size_t kAlignment = 8;

    KtxLevels() = default;

    [[nodiscard]] std::vector<std::uint8_t> readRange(std::uint64_t offset, std::uint64_t length) const;
    [[nodiscard]] std::uint8_t getModel() const noexcept;
    [[nodiscard]] Records getRecords() const noexcept;
    void readBlock();

    // Reads the frames of a level, from the table after them or, for a level without one, as one frame.
    void readFrames(Level& level) const;
    [[nodiscard]] std::span<const SeekableFrames::Frame> findFrames(int level, std::uint64_t first, std::uint64_t bytes) const noexcept;
    [[nodiscard]] std::uint64_t getRowBytes(int level) const noexcept;

    // The global data of the levels from the first one on, without the records of the images of the larger ones.
    [[nodiscard]] std::vector<std::uint8_t> readGlobal(int first) const;
    [[nodiscard]] std::runtime_error describeDamage() const;
    static std::size_t append(std::vector<std::uint8_t>& bytes, const std::vector<std::uint8_t>& part);
    static void writeWord(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value) noexcept;
    static void writeLong(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value) noexcept;

    std::shared_ptr<io::PackageReader> reader;
    std::uint64_t start = 0;
    std::uint64_t size = 0;
    std::string name;
    std::vector<std::uint8_t> header;
    std::vector<std::uint8_t> descriptor;
    std::vector<Level> levels;
    std::uint64_t globalOffset = 0;
    std::uint64_t globalLength = 0;
    std::uint32_t scheme = 0;

    // The layers of each level with their faces.
    std::uint64_t images = 1;
    int width = 0;
    int height = 0;
    int depth = 0;
    std::optional<gpu::Device::PixelFormat> format{};
    int blockWidth = 1;
    int blockHeight = 1;
};

} // namespace haylen::graphics
