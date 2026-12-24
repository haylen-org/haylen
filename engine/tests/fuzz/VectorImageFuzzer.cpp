#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"

// The entry point libFuzzer calls with each input it generates, which must either read into a vector image that rasterizes within 64 pixels on its longest side or fail with the error of bytes that are not an SVG document with a size.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    try {
        const haylen::graphics::VectorImage image = haylen::graphics::VectorFormats().open(std::span(data, size));
        const haylen::math::Vec2 extent = image.getSize();
        static_cast<void>(image.rasterize(64.0F / std::max(extent.x, extent.y)));
    } catch (const std::runtime_error&) {}
    return 0;
}
