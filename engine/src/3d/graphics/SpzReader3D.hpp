#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "content/format/BinaryReader.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"

namespace haylen::graphics3d {

// Reads the splats of the compressed format SPZ, which keeps each one in 16 to 20 bytes, by its version, and a byte for each number of its higher harmonics before the compression: files of version 1 to 3, whose one stream of gzip holds every value, and files of version 4, whose streams of Zstandard hold one kind of value each. The bytes are hostile, so every size is checked against what the file can hold before anything of that size is made.
class SpzReader3D final {
  public:
    // Reads the file with the errors of `SplatData3D::fromSpz`.
    [[nodiscard]] static SplatData3D read(std::span<const std::uint8_t> bytes, std::string_view file, SplatData3D::Axes axes);

  private:
    // The numbers of the header that shape the values that follow.
    struct Header {
        std::uint32_t version = 0;
        std::size_t count = 0;
        int degree = 0;
        int fractionalBits = 0;
        bool extended = false;
    };

    // The kinds of values of the splats in the order of the file, each with its bytes for every splat.
    struct Streams {
        std::vector<std::uint8_t> positions;
        std::vector<std::uint8_t> opacities;
        std::vector<std::uint8_t> colors;
        std::vector<std::uint8_t> scales;
        std::vector<std::uint8_t> rotations;
        std::vector<std::uint8_t> harmonics;
    };

    static constexpr std::uint32_t kMagic = 0x5053474EU;
    static constexpr std::uint32_t kFirstZstdVersion = 4;
    static constexpr std::uint32_t kFirstSmallestThreeVersion = 3;
    static constexpr std::uint32_t kHalfFloatVersion = 1;
    static constexpr int kMaxFractionalBits = 23;
    static constexpr std::uint8_t kExtendedFlag = 0x2;
    static constexpr std::size_t kGzipHeaderSize = 16;
    static constexpr std::size_t kZstdHeaderSize = 32;
    static constexpr std::size_t kStreamEntrySize = 16;

    // The most plain bytes that one byte of a file stands for, which bounds the splats that a small file asks for.
    static constexpr std::size_t kMaxRatio = 1032;

    SpzReader3D(std::span<const std::uint8_t> source, std::string_view name) noexcept;

    void readGzip();
    void readZstd();
    void readCounts(content::BinaryReader& reader);

    // The plain bytes of the centers and of the rotations of each splat.
    [[nodiscard]] std::size_t getCenterSize() const noexcept;
    [[nodiscard]] std::size_t getRotationSize() const noexcept;

    // Gives every stream the size that the header asks for and returns the ones that hold anything, in the order of the file.
    [[nodiscard]] std::vector<std::span<std::uint8_t>> makeStreams();
    [[nodiscard]] SplatData3D decode(SplatData3D::Axes axes) const;
    [[nodiscard]] math::Vec3 decodePosition(std::size_t splat) const;
    [[nodiscard]] math::Quat decodeRotation(std::size_t splat) const noexcept;
    [[nodiscard]] static math::Quat decodeFirstThree(const std::uint8_t* source) noexcept;
    [[nodiscard]] static math::Quat decodeSmallestThree(const std::uint8_t* source) noexcept;

    // Whether a coefficient of a degree changes its sign as the cloud turns by half a turn around `y`, the turn between the two axes.
    [[nodiscard]] static bool isTurned(int degree, int coefficient) noexcept;
    [[noreturn]] void fail() const;

    std::span<const std::uint8_t> bytes;
    std::string_view file;
    Header header;
    Streams streams;
};

} // namespace haylen::graphics3d
