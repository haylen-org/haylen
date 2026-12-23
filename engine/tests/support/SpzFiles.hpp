#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace haylen::test {

// Writes the files of compressed gaussian splats that tests read, in every version of SPZ, from the numbers that the format stores, so a test names the values that a reader decodes and changes one field at a time.
class SpzFiles final {
  public:
    // The fields of the header and the values of every splat, each kind one after another as the file stores them.
    struct File {
        std::uint32_t version = 4;
        std::uint32_t count = 0;
        std::uint8_t degree = 0;
        std::uint8_t fractionalBits = 12;
        std::uint8_t flags = 0;
        std::vector<std::uint8_t> positions{};
        std::vector<std::uint8_t> opacities{};
        std::vector<std::uint8_t> colors{};
        std::vector<std::uint8_t> scales{};
        std::vector<std::uint8_t> rotations{};
        std::vector<std::uint8_t> harmonics{};
    };

    // Two splats of degree 1 in the way of the version: one at (1, 2, 3) without a turn, opaque, a meter wide along each axis, whose first color channel is as bright as the format goes, and one at (-0.5, 0, 0.25) turned a quarter around `y`, with a fifth of the opacity and a scale of `exp(-1)`. The coefficients of degree 1 are half in the red, the green and the blue in turn for the first splat and 0 for the second.
    [[nodiscard]] static File two(std::uint32_t version);

    // Packs the file as the version stores it: one stream of gzip up to version 3 and a stream of Zstandard for each kind of value in version 4.
    [[nodiscard]] static std::vector<std::uint8_t> write(const File& file);

    // Packs bytes as one stream of gzip and as one frame of Zstandard.
    [[nodiscard]] static std::vector<std::uint8_t> gzip(std::span<const std::uint8_t> plain);
    [[nodiscard]] static std::vector<std::uint8_t> zstd(std::span<const std::uint8_t> plain);

  private:
    [[nodiscard]] static std::vector<std::span<const std::uint8_t>> getStreams(const File& file);
    static void append(std::vector<std::uint8_t>& bytes, std::uint64_t value, std::size_t size);
    static void append(std::vector<std::uint8_t>& bytes, std::span<const std::uint8_t> values);
};

} // namespace haylen::test
