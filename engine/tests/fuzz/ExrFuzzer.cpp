#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "content/ExrConverter.hpp"
#include "content/KtxFileWriter.hpp"

// The entry point libFuzzer calls with each input it generates, which follows the signature of an OpenEXR file so the reader reads past it. The content tool must either convert the light of an image of at most 1024 pixels on a side into the half floats of its mip levels and the KTX2 file of them, or fail with the error of data that is not such an image.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::vector<std::uint8_t> encoded{0x76, 0x2F, 0x31, 0x01};
    encoded.insert(encoded.end(), data, data + size);
    try {
        const haylen::graphics::HdrImage image = haylen::tools::content::ExrConverter::decode(encoded, 1024);
        const std::vector<std::vector<std::uint16_t>> levels = image.toHalfLevels(true);
        (void)haylen::tools::content::KtxFileWriter::writeHalfFloats(image.getWidth(), image.getHeight(), levels);
    } catch (const std::runtime_error&) {}
    return 0;
}
