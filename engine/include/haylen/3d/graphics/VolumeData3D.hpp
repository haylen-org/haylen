#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class TextureImage;
}

namespace haylen::graphics3d {

// The values of a volume, one number for each cell of a grid in space, such as the density of a scan of a body, the heat of a simulation or the thickness of smoke, which `Volume3D` draws and any number of them share. The first value lies at the corner of the smallest x, y and z, the next ones follow along x, then along y and then along z. The data keeps the lowest and the highest value of each block of cells, by which a ray skips the blocks that show nothing. A worker may make it, and it changes on the frame thread.
class VolumeData3D final {
  public:
    // How many values lie along each axis.
    struct Size {
        int width = 0;
        int height = 0;
        int depth = 0;

        friend bool operator==(const Size&, const Size&) = default;
    };

    // A box of values, from its first one along each axis.
    struct Region {
        int x = 0;
        int y = 0;
        int z = 0;
        Size size{};
    };

    // How the GPU keeps a value: a byte that counts from 0 to 1, or a half float of any value up to `kLargest`.
    enum class Format : std::uint8_t {
        Byte,
        Half,
    };

    // The largest size of a value of half floats.
    static constexpr float kLargest = 65504.0F;

    // The values become half floats. Throws `std::invalid_argument` for a size below 1 along an axis, for a count of values that does not fill it and for a value that is not finite or larger than `kLargest`.
    [[nodiscard]] static std::shared_ptr<VolumeData3D> fromValues(Size size, std::span<const float> values);

    // Every byte is a value from 0 to 1. Throws `std::invalid_argument` as `fromValues` does.
    [[nodiscard]] static std::shared_ptr<VolumeData3D> fromBytes(Size size, std::span<const std::uint8_t> values);

    // Takes the first level of a volume of a KTX2 file in the format `r8`, `r16Float` or `r32Float`. Throws `std::invalid_argument`, naming the file, for any other image and for values that `fromValues` refuses.
    [[nodiscard]] static std::shared_ptr<VolumeData3D> fromImage(const graphics::TextureImage& image, std::string_view file);

    [[nodiscard]] Size getSize() const noexcept {
        return size;
    }
    [[nodiscard]] Format getFormat() const noexcept {
        return format;
    }

    // The lowest and the highest value.
    [[nodiscard]] math::FloatRange getRange() const noexcept {
        return range;
    }

    // Changes a box of values, which every volume of the data shows in its next frame. Throws `std::invalid_argument` as `fromValues` does and for a box that reaches past the data, and leaves the data as it was.
    void update(const Region& region, std::span<const float> values);

    // The value at a place of the box of the data, from 0 at its first corner to 1 at the opposite one along each axis, blended from the values around it as the GPU blends them. A place past the box takes the value of its edge.
    [[nodiscard]] float sample(math::Vec3 place) const noexcept;

    // How many blocks of cells lie along each axis, how many cells a block has along each, and the lowest and the highest value that `sample` gives inside each block, in the order of the values.
    [[nodiscard]] Size getBlockCounts() const noexcept {
        return blockCounts;
    }
    [[nodiscard]] int getBlockSide() const noexcept {
        return blockSide;
    }
    [[nodiscard]] std::span<const math::FloatRange> getBlocks() const noexcept {
        return blocks;
    }

    // Grows with every change of the values, of all of them and of those of one slice along z, by which a copy on the GPU takes only the slices that changed.
    [[nodiscard]] std::uint64_t getVersion() const noexcept {
        return version;
    }
    [[nodiscard]] std::uint64_t getSliceVersion(int slice) const {
        return sliceVersions.at(static_cast<std::size_t>(slice));
    }

    // The values as the GPU reads them, of all slices and of one of them.
    [[nodiscard]] std::span<const std::byte> getBytes() const noexcept;
    [[nodiscard]] std::span<const std::byte> getSliceBytes(int slice) const;

  private:
    // The blocks along the longest axis, which the sides of `kBlockSides` stay near.
    static constexpr int kMostBlocks = 32;
    static constexpr std::array<int, 4> kBlockSides{8, 16, 32, 64};

    VolumeData3D(Size counts, Format kept);

    static void check(Size size, std::size_t given);
    [[nodiscard]] static bool areValid(std::span<const float> values) noexcept;
    static void check(std::span<const float> values);
    [[nodiscard]] static std::uint64_t count(Size size) noexcept;

    void finish();
    void gatherBlocks(const Region& region);
    [[nodiscard]] math::FloatRange gatherBlock(int x, int y, int z) const noexcept;
    void put(std::size_t place, float value) noexcept;
    [[nodiscard]] float get(std::size_t place) const noexcept;
    [[nodiscard]] std::size_t getPlace(int x, int y, int z) const noexcept;

    Size size;
    Format format = Format::Byte;

    // One of the two holds the values, by the format.
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint16_t> halves;

    int blockSide = kBlockSides.front();
    Size blockCounts;
    std::vector<math::FloatRange> blocks;
    math::FloatRange range;
    std::uint64_t version = 0;
    std::vector<std::uint64_t> sliceVersions;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::VolumeData3D::Format> : EnumTable<haylen::graphics3d::VolumeData3D::Format> {
    static constexpr std::array<Entry, 2> kNames{{{"byte", Value::Byte}, {"half", Value::Half}}};
};

} // namespace haylen::core
