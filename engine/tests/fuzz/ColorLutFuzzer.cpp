#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

#include "haylen/graphics/ColorLut.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as a `.cube` file and as a `.3dl` file, each of which must read into a table that samples and makes its texels or fail with the error of a table it cannot read.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> bytes(data, size);
    for (const bool cube : {true, false}) {
        try {
            const haylen::graphics::ColorLut lut = cube ? haylen::graphics::ColorLut::parseCube(bytes, "fuzz.cube") : haylen::graphics::ColorLut::parse3dl(bytes, "fuzz.3dl");
            static_cast<void>(lut.sample({0.25F, 0.5F, 0.75F}));
            static_cast<void>(lut.toHalfTexels());
        } catch (const std::invalid_argument&) {}
    }
    return 0;
}
