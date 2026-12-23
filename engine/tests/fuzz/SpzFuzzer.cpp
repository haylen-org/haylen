#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/SplatData3D.hpp"
#include "support/SpzFiles.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as a file of compressed splats and as the plain bytes of a file of version 1 to 3, packed as gzip, so the inputs reach the values behind the compression too. The reader may refuse a file only as one that is damaged or holds too many splats, and every number of a cloud that reads is one that a gaussian takes.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> input(data, size);
    const std::vector<std::uint8_t> packed = haylen::test::SpzFiles::gzip(input);
    for (const std::span<const std::uint8_t> bytes : {input, std::span<const std::uint8_t>(packed)}) {
        try {
            haylen::graphics3d::SplatData3D::fromSpz(bytes, "fuzz.spz", haylen::graphics3d::SplatData3D::Axes::LeftUpFront).validate();
        } catch (const std::runtime_error&) {}
    }

    return 0;
}
